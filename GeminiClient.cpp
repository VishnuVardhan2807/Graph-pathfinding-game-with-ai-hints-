#include "GeminiClient.h"
#include <curl/curl.h>
#include <cstdlib>
#include <sstream>
#include <iostream>

GeminiClient::GeminiClient() {
    const char* key = std::getenv("GEMINI_API_KEY");
    if (key != nullptr) apiKey_ = key;
}

Urgency GeminiClient::computeUrgency(int remainingDistance, int trapsNearby) {
    // Hint tone adapts: relaxed when far from the exit, urgent when close,
    // critical when very close or surrounded by traps.
    if (remainingDistance <= 2 || trapsNearby >= 2) return Urgency::Critical;
    if (remainingDistance <= 6) return Urgency::Urgent;
    return Urgency::Calm;
}

namespace {
// libcurl write callback - appends received bytes into a std::string.
size_t writeCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total = size * nmemb;
    static_cast<std::string*>(userp)->append(static_cast<char*>(contents), total);
    return total;
}

// Escapes a string for safe embedding inside a JSON string literal.
std::string jsonEscape(const std::string& s) {
    std::ostringstream out;
    for (char c : s) {
        switch (c) {
            case '"':  out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\n': out << "\\n";  break;
            case '\r': out << "\\r";  break;
            case '\t': out << "\\t";  break;
            default:   out << c;
        }
    }
    return out.str();
}
} // namespace

std::string GeminiClient::callGeminiAPI(const std::string& prompt) {
    CURL* curl = curl_easy_init();
    if (!curl) return "";

    std::string url =
        "https://generativelanguage.googleapis.com/v1beta/models/"
        "gemini-flash-latest:generateContent?key=" + apiKey_;

    std::ostringstream body;
    body << "{\"contents\":[{\"parts\":[{\"text\":\"" << jsonEscape(prompt) << "\"}]}],"
         << "\"generationConfig\":{\"maxOutputTokens\":60,\"temperature\":0.8}}";

    std::string responseStr;
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.str().c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseStr);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        std::cerr << "[GeminiClient] curl error: " << curl_easy_strerror(res) << "\n";
        return "";
    }
    return responseStr;
}

std::string GeminiClient::extractTextField(const std::string& json) {
    // Minimal, dependency-free extraction of the first "text":"..." field
    // from the Gemini response JSON (avoids pulling in a full JSON library
    // for a single field).
    const std::string key = "\"text\": \"";
    size_t pos = json.find(key);
    if (pos == std::string::npos) {
        const std::string key2 = "\"text\":\"";
        pos = json.find(key2);
        if (pos == std::string::npos) return "";
        pos += key2.size();
    } else {
        pos += key.size();
    }

    std::string out;
    for (size_t i = pos; i < json.size(); ++i) {
        char c = json[i];
        if (c == '\\' && i + 1 < json.size()) {
            char next = json[i + 1];
            if (next == 'n') { out += ' '; ++i; continue; }
            if (next == '"' || next == '\\') { out += next; ++i; continue; }
            continue;
        }
        if (c == '"') break;
        out += c;
    }
    return out;
}

std::string GeminiClient::fallbackHint(const Grid& grid, const Pos& player, const Pos& exit,
                                        const AStarResult& optimalPath, Urgency urgency) {
    std::string direction;
    if (optimalPath.found && optimalPath.path.size() > 1) {
        Pos next = optimalPath.path[1];
        if (next.first < player.first) direction = "north";
        else if (next.first > player.first) direction = "south";
        else if (next.second < player.second) direction = "west";
        else direction = "east";
    } else {
        direction = "any open direction";
    }

    switch (urgency) {
        case Urgency::Calm:
            return "You've got time. Try heading " + direction + " toward the exit.";
        case Urgency::Urgent:
            return "Careful now - head " + direction + ", the exit is close.";
        case Urgency::Critical:
        default:
            return "Danger! Move " + direction + " immediately, the exit is right there.";
    }
}

std::string GeminiClient::getHint(const Grid& grid, const Pos& player, const Pos& exit,
                                   const AStarResult& optimalPath, Urgency urgency,
                                   int wrongMoveCount) {
    if (!isConfigured()) {
        return fallbackHint(grid, player, exit, optimalPath, urgency);
    }

    std::string urgencyWord =
        urgency == Urgency::Calm ? "calm and encouraging" :
        urgency == Urgency::Urgent ? "urgent and alert" : "critical and intense";

    std::ostringstream pathStr;
    if (optimalPath.found) {
        for (auto& p : optimalPath.path) pathStr << "(" << p.first << "," << p.second << ") ";
    }

    std::ostringstream prompt;
    prompt << "You are a dungeon-game companion giving a ONE-sentence narrative hint. "
           << "Tone must be " << urgencyWord << ". "
           << "Player is at row " << player.first << " col " << player.second
           << ". Exit is at row " << exit.first << " col " << exit.second << ". "
           << "Optimal remaining A* path (row,col pairs): " << pathStr.str() << ". "
           << "Player has made " << wrongMoveCount << " wrong move(s) so far. "
           << "Give a short, vivid, in-character hint nudging the player toward the first "
           << "step of that path. Do not mention coordinates or the word A*.";

    std::string raw = callGeminiAPI(prompt.str());
    if (raw.empty()) {
        return fallbackHint(grid, player, exit, optimalPath, urgency);
    }

    std::string text = extractTextField(raw);
    if (text.empty()) {
        return fallbackHint(grid, player, exit, optimalPath, urgency);
    }
    return text;
}

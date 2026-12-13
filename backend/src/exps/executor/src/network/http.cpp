#include "dm.hpp"
#include <curl/curl.h>

namespace script {
namespace http {

namespace {

static size_t writebody(char* data, size_t size, size_t count, void* context) {
    auto* result = static_cast<Buffer*>(context);
    result->body.append(data, size * count);

    return size * count;
}

static size_t writeheader(char* data, size_t size, size_t count, void* context) {
    auto* result = static_cast<Buffer*>(context);
    std::string line(data, size * count);

    while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
        line.pop_back();

    if (line.starts_with("HTTP/")) {
        result->headers.clear();
        auto status = line.find(' ');
        auto reason = status == std::string::npos ? status : line.find(' ', status + 1);
        result->statusMessage = reason == std::string::npos ? "" : line.substr(reason + 1);

        return size * count;
    }

    auto colon = line.find(':');
    if (colon == std::string::npos)
        return size * count;

    auto key = line.substr(0, colon);
    auto start = line.find_first_not_of(' ', colon + 1);
    auto value = start == std::string::npos ? std::string{} : line.substr(start);

    if (!key.empty())
        result->headers[std::move(key)] = std::move(value);

    return size * count;
}

}

Response request(const Request& options) {
    return request(options.method, options.url, options.headers, options.body);
}

Response request(const std::string& method, const std::string& url, const std::map<std::string, std::string>& headers, const std::string& body) {
    Response result;
    static const bool ready = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;

    if (!ready)
        return result;

    CURL* curl = curl_easy_init();
    if (!curl)
        return result;

    Buffer buffer;
    struct curl_slist* list = nullptr;

    for (const auto& [key, value] : headers) {
        if (key.empty())
            continue;

        auto next = curl_slist_append(list, (key + ": " + value).c_str());
        if (!next) {
            curl_slist_free_all(list);
            curl_easy_cleanup(curl);
            return result;
        }

        list = next;
    }

    auto verb = method.empty() ? "GET" : method;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, verb.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
    // http(s) only, redirects included
    if (curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https") != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "http,https") != CURLE_OK) {
        curl_slist_free_all(list);
        curl_easy_cleanup(curl);
        return result;
    }
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writebody);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buffer);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, writeheader);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &buffer);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");

    if (!body.empty() && verb != "GET" && verb != "HEAD") {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.data());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    }

    auto code = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);

    curl_slist_free_all(list);
    curl_easy_cleanup(curl);

    if (code != CURLE_OK)
        return result;

    result.status = static_cast<int>(status);
    result.ok = result.status >= 200 && result.status < 300;
    result.message = std::move(buffer.statusMessage);
    result.headers = std::move(buffer.headers);
    result.body = std::move(buffer.body);

    return result;
}

}
}

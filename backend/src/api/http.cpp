#include "dm.hpp"
#include <httplib.h>

namespace api {

Server::Server(std::shared_ptr<config::State> value) : settings(std::move(value)), http(std::make_unique<httplib::Server>()) {
    static constexpr size_t limit = 2097152;

    http->set_read_timeout(2);
    http->set_write_timeout(2);
    http->set_keep_alive_max_count(1);
    http->set_payload_max_length(limit);
    http->new_task_queue = [] { return new httplib::ThreadPool(1); };

    http->set_socket_options([](auto socket) {
        httplib::set_socket_opt(socket, SOL_SOCKET, SO_REUSEADDR, 1);
    });

    http->set_error_handler([](const httplib::Request&, httplib::Response& response) {
        response.set_content("{\"error\":\"" + std::string(httplib::status_message(response.status)) + "\"}", "application/json");
    });

    http->set_pre_request_handler([](const httplib::Request& request, httplib::Response& response) {
        // local clients only: reject browser requests and foreign hosts
        auto port = std::to_string(request.local_port);
        auto host = request.get_header_value("Host");
        bool browser = request.has_header("Origin") || request.has_header("Sec-Fetch-Site") ||
            request.has_header("Sec-Fetch-Mode") || request.has_header("Referer");
        if (request.get_header_value_count("Host") != 1 ||
            (host != "127.0.0.1:" + port && host != "localhost:" + port) || browser)
            response.status = 403;
        else if (request.has_header("Transfer-Encoding") || request.get_header_value_count("Content-Length") > 1)
            response.status = 400;
        else if (request.get_header_value_u64("Content-Length") > limit)
            response.status = 413;
        else if ((request.method == "PATCH" || request.method == "POST") && !request.has_header("Content-Length"))
            response.status = 411;
        else
            return httplib::Server::HandlerResponse::Unhandled;

        return httplib::Server::HandlerResponse::Handled;
    });

    auto handle = [this](const httplib::Request& request, httplib::Response& response) {
        client(request, response);
    };

    http->Get("/.*", handle);
    http->Patch("/.*", handle);
    http->Post("/.*", handle);
    http->Put("/.*", handle);
    http->Delete("/.*", handle);
}

Server::~Server() {
    stop();
}

bool Server::start(uint16_t port) {
    if (thread.joinable() || !settings || !http->bind_to_port("127.0.0.1", port))
        return false;

    thread = std::thread([this] { http->listen_after_bind(); });
    http->wait_until_ready();
    return http->is_running();
}

void Server::stop() {
    http->stop();

    if (thread.joinable())
        thread.join();
}

void Server::client(const httplib::Request& request, httplib::Response& response) {
    const auto& path = request.target;

    if (path.size() < 2 || path[0] != '/' || path.find('?') != std::string::npos || path.find("//") != std::string::npos || path.back() == '/') {
        response.status = 404;
        return;
    }

    auto feature = path.substr(1);

    if (feature == "import" || feature == "export") {
        if ((feature == "import" && request.method != "POST") || (feature == "export" && request.method != "GET")) {
            response.status = 405;
            return;
        }

        if (feature == "import" && !settings->load(request.body)) {
            response.status = 400;
            return;
        }

        std::string json;
        if (!config::readSettings(settings->current(), json)) {
            response.status = 500;
            return;
        }

        response.set_content(json, "application/json");
        return;
    }

    if (route && (feature == "bindcapture" || feature == "version" || feature == "game" || feature == "remote" || feature == "players" || feature.rfind("players/", 0) == 0 || feature == "instances" || feature.rfind("instances/", 0) == 0)) {
        auto result = route(request.method, feature, request.body);
        response.status = result.first;

        if (result.first < 400)
            response.set_content(result.second, "application/json");

        return;
    }

    std::string current, defaults;

    if (!config::readSettings(settings->defaults(), feature, defaults)) {
        response.status = 404;
        return;
    }

    if (request.method == "PATCH") {
        if (!settings->update(feature, request.body)) {
            response.status = 400;
            return;
        }
    } else if (request.method != "GET") {
        response.status = 405;
        return;
    }

    if (!config::readSettings(settings->current(), feature, current)) {
        response.status = 404;
        return;
    }

    response.set_content("{\"current\":" + current + ",\"defaults\":" + defaults + "}", "application/json");
}

}

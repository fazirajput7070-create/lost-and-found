#include "record_store.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketHandle = SOCKET;
const SocketHandle INVALID_SOCKET_HANDLE = INVALID_SOCKET;
void closeSocket(SocketHandle socket) { closesocket(socket); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
const SocketHandle INVALID_SOCKET_HANDLE = -1;
void closeSocket(SocketHandle socket) { close(socket); }
#endif

const std::size_t MAX_REQUEST_SIZE = 32768;
std::string expectedAuthorization;

struct HttpRequest {
    std::string method;
    std::string path;
    std::string body;
    std::string authorization;
};

std::string base64Encode(const std::string& value) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string encoded;
    unsigned int buffer = 0;
    int bits = -6;

    for (unsigned char character : value) {
        buffer = (buffer << 8) | character;
        bits += 8;
        while (bits >= 0) {
            encoded += alphabet[(buffer >> bits) & 0x3f];
            bits -= 6;
        }
    }
    if (bits > -6) {
        encoded += alphabet[((buffer << 8) >> (bits + 8)) & 0x3f];
    }
    while (encoded.size() % 4 != 0) {
        encoded += '=';
    }
    return encoded;
}

bool constantTimeEquals(const std::string& first, const std::string& second) {
    const std::size_t length = std::max(first.size(), second.size());
    unsigned int difference =
        static_cast<unsigned int>(first.size() ^ second.size());
    for (std::size_t i = 0; i < length; ++i) {
        const unsigned char firstCharacter =
            i < first.size() ? static_cast<unsigned char>(first[i]) : 0;
        const unsigned char secondCharacter =
            i < second.size() ? static_cast<unsigned char>(second[i]) : 0;
        difference |= firstCharacter ^ secondCharacter;
    }
    return difference == 0;
}

bool isAuthorized(const HttpRequest& request) {
    return constantTimeEquals(request.authorization, expectedAuthorization);
}

std::string jsonEscape(const std::string& value) {
    std::ostringstream result;
    for (unsigned char character : value) {
        switch (character) {
            case '"':
                result << "\\\"";
                break;
            case '\\':
                result << "\\\\";
                break;
            case '\b':
                result << "\\b";
                break;
            case '\f':
                result << "\\f";
                break;
            case '\n':
                result << "\\n";
                break;
            case '\r':
                result << "\\r";
                break;
            case '\t':
                result << "\\t";
                break;
            default:
                if (character < 0x20) {
                    const char hex[] = "0123456789abcdef";
                    result << "\\u00" << hex[character >> 4]
                           << hex[character & 0x0f];
                } else {
                    result << character;
                }
        }
    }
    return result.str();
}

std::string recordToJson(const Record& record) {
    std::ostringstream json;
    json << "{\"id\":" << record.id
         << ",\"type\":\"" << jsonEscape(record.type)
         << "\",\"item\":\"" << jsonEscape(record.item)
         << "\",\"location\":\"" << jsonEscape(record.location)
         << "\",\"date\":\"" << jsonEscape(record.date)
         << "\",\"contact\":\"" << jsonEscape(record.contact)
         << "\",\"status\":\"" << jsonEscape(record.status) << "\"}";
    return json.str();
}

std::string recordsToJson(const Record records[], int count) {
    std::ostringstream json;
    json << '[';
    for (int i = 0; i < count; ++i) {
        if (i > 0) {
            json << ',';
        }
        json << recordToJson(records[i]);
    }
    json << ']';
    return json.str();
}

std::string matchesToJson(const Record records[], const Match matches[],
                          int count) {
    std::ostringstream json;
    json << '[';
    for (int i = 0; i < count; ++i) {
        if (i > 0) {
            json << ',';
        }
        json << "{\"percentage\":" << matches[i].percentage
             << ",\"lost\":" << recordToJson(records[matches[i].lostIndex])
             << ",\"found\":"
             << recordToJson(records[matches[i].foundIndex]) << '}';
    }
    json << ']';
    return json.str();
}

std::string decodeFormValue(const std::string& value, bool& valid) {
    std::string decoded;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '+') {
            decoded += ' ';
        } else if (value[i] == '%') {
            if (i + 2 >= value.size()) {
                valid = false;
                return {};
            }
            auto hexValue = [](char character) {
                if (character >= '0' && character <= '9') {
                    return character - '0';
                }
                character = static_cast<char>(
                    std::tolower(static_cast<unsigned char>(character)));
                if (character >= 'a' && character <= 'f') {
                    return character - 'a' + 10;
                }
                return -1;
            };
            const int high = hexValue(value[i + 1]);
            const int low = hexValue(value[i + 2]);
            if (high < 0 || low < 0) {
                valid = false;
                return {};
            }
            decoded += static_cast<char>(high * 16 + low);
            i += 2;
        } else {
            decoded += value[i];
        }
    }
    return decoded;
}

std::map<std::string, std::string> parseForm(const std::string& body,
                                              bool& valid) {
    std::map<std::string, std::string> fields;
    std::size_t start = 0;
    valid = true;

    while (start <= body.size()) {
        const std::size_t end = body.find('&', start);
        const std::string part = body.substr(
            start, end == std::string::npos ? std::string::npos : end - start);
        const std::size_t equals = part.find('=');
        if (equals == std::string::npos) {
            valid = false;
            return {};
        }

        const std::string key = decodeFormValue(part.substr(0, equals), valid);
        const std::string value =
            decodeFormValue(part.substr(equals + 1), valid);
        if (!valid || key.empty() || fields.count(key) != 0) {
            valid = false;
            return {};
        }
        fields[key] = value;

        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return fields;
}

bool validField(const std::string& value, std::size_t maximumLength) {
    if (value.empty() || value.size() > maximumLength ||
        value.find('|') != std::string::npos) {
        return false;
    }
    for (unsigned char character : value) {
        if (character < 0x20 || character == 0x7f) {
            return false;
        }
    }
    return true;
}

std::size_t maximumFieldLength(const std::string& name) {
    if (name == "item") {
        return 160;
    }
    if (name == "location" || name == "contact") {
        return 120;
    }
    if (name == "date") {
        return 40;
    }
    return 16;
}

std::string errorJson(const std::string& message) {
    return "{\"error\":\"" + jsonEscape(message) + "\"}";
}

bool sendAll(SocketHandle socket, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
#ifdef _WIN32
        const int result = send(socket, data.data() + sent,
                                static_cast<int>(data.size() - sent), 0);
#else
        const ssize_t result = send(socket, data.data() + sent,
                                    data.size() - sent, 0);
#endif
        if (result <= 0) {
            return false;
        }
        sent += static_cast<std::size_t>(result);
    }
    return true;
}

void sendResponse(SocketHandle socket, int status,
                  const std::string& statusText,
                  const std::string& contentType,
                  const std::string& body) {
    std::ostringstream response;
    response << "HTTP/1.1 " << status << ' ' << statusText << "\r\n"
             << "Content-Type: " << contentType << "\r\n"
             << "Content-Length: " << body.size() << "\r\n"
             << "Cache-Control: no-store\r\n"
             << "X-Content-Type-Options: nosniff\r\n"
             << "Connection: close\r\n\r\n"
             << body;
    sendAll(socket, response.str());
}

bool receiveRequest(SocketHandle socket, HttpRequest& request) {
    std::string data;
    char buffer[4096];
    std::size_t headerEnd = std::string::npos;
    std::size_t contentLength = 0;

    while (headerEnd == std::string::npos) {
#ifdef _WIN32
        const int received = recv(socket, buffer, sizeof(buffer), 0);
#else
        const ssize_t received = recv(socket, buffer, sizeof(buffer), 0);
#endif
        if (received <= 0) {
            return false;
        }
        data.append(buffer, static_cast<std::size_t>(received));
        if (data.size() > MAX_REQUEST_SIZE) {
            return false;
        }
        headerEnd = data.find("\r\n\r\n");
    }

    std::istringstream headers(data.substr(0, headerEnd));
    std::string requestLine;
    if (!std::getline(headers, requestLine)) {
        return false;
    }
    if (!requestLine.empty() && requestLine.back() == '\r') {
        requestLine.pop_back();
    }
    std::istringstream firstLine(requestLine);
    std::string version;
    if (!(firstLine >> request.method >> request.path >> version) ||
        version != "HTTP/1.1") {
        return false;
    }

    std::string header;
    while (std::getline(headers, header)) {
        if (!header.empty() && header.back() == '\r') {
            header.pop_back();
        }
        const std::size_t colon = header.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        std::string name = header.substr(0, colon);
        std::transform(name.begin(), name.end(), name.begin(),
                       [](unsigned char ch) {
                           return static_cast<char>(std::tolower(ch));
                       });
        if (name == "content-length") {
            std::istringstream length(header.substr(colon + 1));
            if (!(length >> contentLength) || contentLength > MAX_REQUEST_SIZE) {
                return false;
            }
        } else if (name == "authorization") {
            request.authorization = header.substr(colon + 1);
            const std::size_t first = request.authorization.find_first_not_of(" \t");
            if (first == std::string::npos) {
                request.authorization.clear();
            } else {
                request.authorization.erase(0, first);
                const std::size_t last =
                    request.authorization.find_last_not_of(" \t");
                request.authorization.erase(last + 1);
            }
        }
    }

    const std::size_t bodyStart = headerEnd + 4;
    while (data.size() - bodyStart < contentLength) {
#ifdef _WIN32
        const int received = recv(socket, buffer, sizeof(buffer), 0);
#else
        const ssize_t received = recv(socket, buffer, sizeof(buffer), 0);
#endif
        if (received <= 0) {
            return false;
        }
        data.append(buffer, static_cast<std::size_t>(received));
        if (data.size() > MAX_REQUEST_SIZE + bodyStart) {
            return false;
        }
    }
    request.body = data.substr(bodyStart, contentLength);
    return true;
}

bool readStaticFile(const std::string& path, std::string& body,
                    std::string& contentType) {
    std::string filename;
    if (path == "/" || path == "/index.html") {
        filename = "web/index.html";
        contentType = "text/html; charset=utf-8";
    } else if (path == "/styles.css") {
        filename = "web/styles.css";
        contentType = "text/css; charset=utf-8";
    } else if (path == "/app.js") {
        filename = "web/app.js";
        contentType = "text/javascript; charset=utf-8";
    } else {
        return false;
    }

    std::ifstream input(filename.c_str(), std::ios::binary);
    if (!input) {
        return false;
    }
    std::ostringstream contents;
    contents << input.rdbuf();
    if (input.bad()) {
        return false;
    }
    body = contents.str();
    return true;
}

bool parseId(const std::string& text, int& id) {
    std::istringstream parser(text);
    char extraCharacter;
    return (parser >> id) && !(parser >> extraCharacter) && id > 0;
}

void handleApi(SocketHandle socket, const HttpRequest& request) {
    if (!isAuthorized(request)) {
        sendResponse(socket, 401, "Unauthorized",
                     "application/json; charset=utf-8",
                     errorJson("Sign in to access the reports."));
        return;
    }

    Record records[MAX_RECORDS];
    int count = 0;
    std::string message;
    if (!loadRecords(records, count, message)) {
        sendResponse(socket, 500, "Internal Server Error",
                     "application/json; charset=utf-8", errorJson(message));
        return;
    }

    if (request.path == "/api/records" && request.method == "GET") {
        sendResponse(socket, 200, "OK", "application/json; charset=utf-8",
                     recordsToJson(records, count));
        return;
    }

    if (request.path == "/api/matches" && request.method == "GET") {
        Match matches[5];
        const int matchCount =
            findTopMatches(records, count, matches, 5, 40);
        sendResponse(socket, 200, "OK", "application/json; charset=utf-8",
                     matchesToJson(records, matches, matchCount));
        return;
    }

    if (request.path == "/api/records" && request.method == "POST") {
        if (count == MAX_RECORDS) {
            sendResponse(socket, 409, "Conflict",
                         "application/json; charset=utf-8",
                         errorJson("The record list is full."));
            return;
        }
        bool valid;
        const auto fields = parseForm(request.body, valid);
        const char* required[] = {"type", "item", "location", "date", "contact"};
        if (!valid) {
            sendResponse(socket, 400, "Bad Request",
                         "application/json; charset=utf-8",
                         errorJson("Invalid form data."));
            return;
        }
        for (const char* key : required) {
            if (fields.count(key) == 0 ||
                !validField(fields.at(key), maximumFieldLength(key))) {
                sendResponse(socket, 400, "Bad Request",
                             "application/json; charset=utf-8",
                             errorJson(std::string("Invalid or missing field: ") +
                                       key));
                return;
            }
        }
        if (!validType(fields.at("type"))) {
            sendResponse(socket, 400, "Bad Request",
                         "application/json; charset=utf-8",
                         errorJson("Type must be Lost or Found."));
            return;
        }

        Record record{nextRecordId(records, count), fields.at("type"),
                      fields.at("item"), fields.at("location"),
                      fields.at("date"), fields.at("contact"), "Open"};
        records[count++] = record;
        if (!saveRecords(records, count, message)) {
            sendResponse(socket, 500, "Internal Server Error",
                         "application/json; charset=utf-8", errorJson(message));
            return;
        }
        sendResponse(socket, 201, "Created", "application/json; charset=utf-8",
                     recordToJson(record));
        return;
    }

    const std::string prefix = "/api/records/";
    if (request.path.compare(0, prefix.size(), prefix) != 0) {
        sendResponse(socket, 404, "Not Found",
                     "application/json; charset=utf-8",
                     errorJson("API route not found."));
        return;
    }
    int id;
    if (!parseId(request.path.substr(prefix.size()), id)) {
        sendResponse(socket, 400, "Bad Request",
                     "application/json; charset=utf-8",
                     errorJson("Invalid record ID."));
        return;
    }
    const int index = findRecordById(records, count, id);
    if (index == -1) {
        sendResponse(socket, 404, "Not Found",
                     "application/json; charset=utf-8",
                     errorJson("Record not found."));
        return;
    }

    if (request.method == "DELETE") {
        for (int i = index; i < count - 1; ++i) {
            records[i] = records[i + 1];
        }
        --count;
        if (!saveRecords(records, count, message)) {
            sendResponse(socket, 500, "Internal Server Error",
                         "application/json; charset=utf-8", errorJson(message));
            return;
        }
        sendResponse(socket, 200, "OK", "application/json; charset=utf-8",
                     "{\"deleted\":true}");
        return;
    }

    if (request.method == "PUT") {
        bool valid;
        const auto fields = parseForm(request.body, valid);
        const char* required[] = {
            "type", "item", "location", "date", "contact", "status"};
        if (!valid) {
            sendResponse(socket, 400, "Bad Request",
                         "application/json; charset=utf-8",
                         errorJson("Invalid form data."));
            return;
        }
        for (const char* key : required) {
            if (fields.count(key) == 0 ||
                !validField(fields.at(key), maximumFieldLength(key))) {
                sendResponse(socket, 400, "Bad Request",
                             "application/json; charset=utf-8",
                             errorJson(std::string("Invalid or missing field: ") +
                                       key));
                return;
            }
        }
        if (!validType(fields.at("type")) ||
            !validStatus(fields.at("status"))) {
            sendResponse(socket, 400, "Bad Request",
                         "application/json; charset=utf-8",
                         errorJson("Invalid type or status."));
            return;
        }

        records[index].type = fields.at("type");
        records[index].item = fields.at("item");
        records[index].location = fields.at("location");
        records[index].date = fields.at("date");
        records[index].contact = fields.at("contact");
        records[index].status = fields.at("status");
        if (!saveRecords(records, count, message)) {
            sendResponse(socket, 500, "Internal Server Error",
                         "application/json; charset=utf-8", errorJson(message));
            return;
        }
        sendResponse(socket, 200, "OK", "application/json; charset=utf-8",
                     recordToJson(records[index]));
        return;
    }

    sendResponse(socket, 405, "Method Not Allowed",
                 "application/json; charset=utf-8",
                 errorJson("Method not allowed."));
}

void handleClient(SocketHandle client) {
    HttpRequest request;
    if (!receiveRequest(client, request)) {
        sendResponse(client, 400, "Bad Request",
                     "text/plain; charset=utf-8", "Invalid request.");
        return;
    }

    if (request.path.compare(0, 5, "/api/") == 0) {
        handleApi(client, request);
        return;
    }

    if (request.method == "GET" && request.path == "/healthz") {
        sendResponse(client, 200, "OK", "text/plain; charset=utf-8", "ok");
        return;
    }

    std::string body;
    std::string contentType;
    if (request.method == "GET" &&
        readStaticFile(request.path, body, contentType)) {
        sendResponse(client, 200, "OK", contentType, body);
    } else {
        sendResponse(client, 404, "Not Found", "text/plain; charset=utf-8",
                     "Not found.");
    }
}

int main() {
    const char* configuredPassword = std::getenv("LOST_FOUND_PASSWORD");
    const std::string password =
        configuredPassword ? configuredPassword : "";
    const bool printableAscii = std::all_of(
        password.begin(), password.end(), [](unsigned char character) {
            return character >= 33 && character <= 126;
        });
    if (password.size() < 16 || password.size() > 128 || !printableAscii) {
        std::cerr << "Set LOST_FOUND_PASSWORD to a password with at least "
                     "16 printable ASCII characters (maximum 128) before "
                     "starting the website server.\n";
        return 1;
    }
    expectedAuthorization = "Basic " + base64Encode("owner:" + password);

    int serverPort = 8080;
    if (const char* configuredPort = std::getenv("PORT")) {
        std::istringstream parser(configuredPort);
        char extraCharacter;
        if (!(parser >> serverPort) || (parser >> extraCharacter) ||
            serverPort < 1 || serverPort > 65535) {
            std::cerr << "PORT must be a whole number from 1 to 65535.\n";
            return 1;
        }
    }
    const char* configuredHost = std::getenv("HOST");
    const std::string serverHost =
        configuredHost && configuredHost[0] != '\0'
            ? configuredHost
            : "127.0.0.1";

#ifdef _WIN32
    WSADATA winsockData;
    if (WSAStartup(MAKEWORD(2, 2), &winsockData) != 0) {
        std::cerr << "Could not initialize Winsock.\n";
        return 1;
    }
#endif

    SocketHandle server = socket(AF_INET, SOCK_STREAM, 0);
    if (server == INVALID_SOCKET_HANDLE) {
        std::cerr << "Could not create the web server socket.\n";
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(serverPort));
#ifdef _WIN32
    if (InetPtonA(AF_INET, serverHost.c_str(), &address.sin_addr) != 1) {
#else
    if (inet_pton(AF_INET, serverHost.c_str(), &address.sin_addr) != 1) {
#endif
        std::cerr << "HOST must be a valid IPv4 address.\n";
        closeSocket(server);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

#ifdef _WIN32
    const char reuseAddress = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &reuseAddress,
               sizeof(reuseAddress));
#else
    const int reuseAddress = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &reuseAddress,
               sizeof(reuseAddress));
#endif

    if (bind(server, reinterpret_cast<sockaddr*>(&address),
             sizeof(address)) != 0 ||
        listen(server, 10) != 0) {
        std::cerr << "Could not start the server on " << serverHost << ':'
                  << serverPort << ". The port may already be in use.\n";
        closeSocket(server);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    std::cout << "Lost and Found website running at http://" << serverHost
              << ':' << serverPort
              << "\nKeep this terminal open. Press Ctrl+C to stop.\n";

    while (true) {
        sockaddr_in clientAddress{};
#ifdef _WIN32
        int addressLength = sizeof(clientAddress);
#else
        socklen_t addressLength = sizeof(clientAddress);
#endif
        SocketHandle client = accept(
            server, reinterpret_cast<sockaddr*>(&clientAddress),
            &addressLength);
        if (client == INVALID_SOCKET_HANDLE) {
            std::cerr << "Could not accept a browser connection.\n";
            continue;
        }
        handleClient(client);
        closeSocket(client);
    }
}

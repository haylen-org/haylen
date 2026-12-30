#include "net/HttpService.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <format>
#include <functional>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::net {

void HttpService::start(core::Kernel& kernel, core::JobSystem& jobs, std::string failureHint, HttpInterceptorChain& chain) {
    http = std::make_unique<Http>(jobs, std::move(failureHint), chain);
    owners.emplace(kernel);
    interceptors = &chain;
}

// The client ends every request it still runs, and the answers of the requests of plugins never arrive after it.
void HttpService::stop() noexcept {
    alive.end();
    transfers.clear();
    http.reset();
    owners.reset();
    interceptors = nullptr;
}

Http& HttpService::getHttp() const {
    if (!http) {
        throw std::logic_error("The HTTP client of the engine has not started.");
    }

    return *http;
}

void HttpService::addInterceptor(std::string_view name, HttpInterceptorClient interceptor, core::Lifetime lifetime) {
    getHttp().addInterceptor(std::make_shared<Interceptor>(std::string(name), interceptor), std::move(lifetime));
}

// A request whose callback throws hands the failure to the engine, since no caller hears it. The end of its owner cancels it, and the end of the service keeps its answer from a plugin that goes on without the engine.
HaylenHandle HttpService::send(const HttpClient::Request& info, const HttpClient::SendOptions& options, HaylenCallback done) {
    auto callback = std::make_shared<core::ContractCallback>(done);
    Http& client = getHttp();
    const core::Lifetime owner = options.owner != 0 ? owners->toLifetime(options.owner) : alive.getLifetime();
    Http::Request request = readRequest(info);
    std::erase_if(transfers, [](const auto& entry) { return !entry.second.isActive(); });
    std::function<void(Http::Result)> answer = [callback](Http::Result result) { deliver(*callback, result); };
    const Http::Transfer transfer = client.send(std::move(request), alive.getLifetime().guard(std::move(answer)), {.owner = owner});
    transfers.emplace(transfer.getNumber(), transfer);
    return transfer.getNumber();
}

void HttpService::cancel(HaylenHandle request) noexcept {
    const auto found = transfers.find(request);
    if (found != transfers.end()) {
        found->second.cancel();
    }
}

void HttpService::setHeader(HaylenHandle request, std::string_view name, std::string_view value) {
    checkHeader(name, value);
    Http::Request& prepared = findPreparing(request).request;
    eraseHeader(prepared.headers, name);
    prepared.headers.emplace_back(name, value);
}

void HttpService::removeHeader(HaylenHandle request, std::string_view name) {
    eraseHeader(findPreparing(request).request.headers, name);
}

void HttpService::setUrl(HaylenHandle request, std::string_view url) {
    checkUrl(url);
    findPreparing(request).request.url = url;
}

void HttpService::answer(HaylenHandle request, const HttpClient::Response& response) {
    findPreparing(request).answered = readResponse(response);
}

HaylenHandle HttpService::hold(HaylenHandle request, const HttpClient::HoldOptions& options) {
    static_cast<void>(findPreparing(request));
    const core::Lifetime owner = options.owner != 0 ? owners->toLifetime(options.owner) : core::Lifetime();
    try {
        return interceptors->hold(request, {.owner = owner, .seconds = options.seconds, .reason = std::string(options.reason)});
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_STALE, error.what());
    }
}

void HttpService::releaseHold(HaylenHandle hold) {
    if (interceptors == nullptr || !interceptors->release(hold)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The hold {} of an HTTP request ended already, since it was released, its time passed, its owner ended or its request did.", hold));
    }
}

// The request reaches the interceptor with copies of its method and its address, so what the interceptor reads stays as it was while it changes the request, and an answer that it gives goes to the request in the chain.
std::optional<Http::Response> HttpService::Interceptor::prepare(std::uint64_t number, Http::Request& request) {
    const std::string method = request.method;
    const std::string url = request.url;
    const HttpClient::Request info{.method = method, .url = url, .headers = writeHeaders(request.headers), .body = std::as_bytes(std::span(request.body)), .timeout = std::chrono::duration<float>(request.timeout).count(), .maxResponseBytes = request.maxResponseBytes, .next = nullptr};
    client.prepare(number, info);
    return std::nullopt;
}

void HttpService::Interceptor::complete(const Http::Request& request, const Http::Result& result) {
    const HttpClient::Request info{.method = request.method, .url = request.url, .headers = writeHeaders(request.headers), .body = std::as_bytes(std::span(request.body)), .timeout = std::chrono::duration<float>(request.timeout).count(), .maxResponseBytes = request.maxResponseBytes, .next = nullptr};
    HttpClient::Answer answer{};
    if (!result.isOk()) {
        answer.failure = toFailure(result.getFailure().code);
        answer.message = result.getFailure().message;
    } else {
        const Http::Response& response = result.getValue();
        answer.response = {.status = response.head.status, .url = response.head.url, .headers = writeHeaders(response.head.headers), .body = std::as_bytes(std::span(response.body)), .next = nullptr};
    }

    client.complete(info, answer);
}

bool HttpService::Interceptor::hearsContent() const {
    return client.hearsContent();
}

HttpInterceptorChain::Preparing& HttpService::findPreparing(std::uint64_t number) const {
    HttpInterceptorChain::Preparing* found = interceptors != nullptr ? interceptors->findPreparing(number) : nullptr;
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("No interceptor prepares the HTTP request {} now, and a request changes only while the \"prepare\" of an interceptor runs or an interceptor holds it.", number));
    }

    return *found;
}

void HttpService::deliver(const core::ContractCallback& done, const Http::Result& result) {
    HttpClient::Answer answer{};
    if (!result.isOk()) {
        answer.failure = toFailure(result.getFailure().code);
        answer.message = result.getFailure().message;
    } else {
        const Http::Response& response = result.getValue();
        answer.response = {.status = response.head.status, .url = response.head.url, .headers = writeHeaders(response.head.headers), .body = std::as_bytes(std::span(response.body)), .next = nullptr};
    }

    done.invoke(HttpClient::Answer::toC(answer).header);
}

// A line break in a header would start another header or the body, so the client refuses it.
void HttpService::checkHeader(std::string_view name, std::string_view value) {
    const auto breaks = [](char character) { return character == '\r' || character == '\n'; };
    if (name.empty() || std::ranges::any_of(name, breaks) || std::ranges::any_of(value, breaks)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The HTTP header \"{}\" needs a name and no line break in its name or its value.", name));
    }
}

void HttpService::checkUrl(std::string_view url) {
    if (!url.starts_with("http://") && !url.starts_with("https://")) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The address \"{}\" of an HTTP request needs to start with \"http://\" or \"https://\".", url));
    }
}

void HttpService::eraseHeader(Http::Headers& headers, std::string_view name) {
    // clang-format off
    std::erase_if(headers, [name](const std::pair<std::string, std::string>& header) {
        return std::ranges::equal(header.first, name, [](char left, char right) { return std::tolower(static_cast<unsigned char>(left)) == std::tolower(static_cast<unsigned char>(right)); });
    });
    // clang-format on
}

Http::Headers HttpService::readHeaders(const core::Variant& headers) {
    Http::Headers read;
    if (headers.getKind() == core::Variant::Kind::Null) {
        return read;
    }

    if (headers.getKind() != core::Variant::Kind::List) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The headers of an HTTP request are a list in which each header is a list of its name and its value.");
    }

    for (const core::Variant& header : headers.getList()) {
        const bool pair = header.getKind() == core::Variant::Kind::List && header.getList().size() == 2;
        if (!pair || header.getList()[0].getKind() != core::Variant::Kind::String || header.getList()[1].getKind() != core::Variant::Kind::String) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "Each header of an HTTP request is a list of its name and its value, both texts.");
        }

        const std::string& name = header.getList()[0].getString();
        const std::string& value = header.getList()[1].getString();
        checkHeader(name, value);
        read.emplace_back(name, value);
    }

    return read;
}

core::Variant HttpService::writeHeaders(const Http::Headers& headers) {
    std::vector<core::Variant> written;
    written.reserve(headers.size());
    for (const auto& [name, value] : headers) {
        written.push_back(core::Variant::fromList({core::Variant::fromString(name), core::Variant::fromString(value)}));
    }

    return core::Variant::fromList(std::move(written));
}

Http::Request HttpService::readRequest(const HttpClient::Request& info) {
    checkUrl(info.url);
    if (!(info.timeout > 0.0F) || !std::isfinite(info.timeout)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The timeout of the HTTP request to \"{}\" needs to be a number of seconds above 0.", info.url));
    }

    const auto* body = reinterpret_cast<const char*>(info.body.data());
    Http::Request request{.method = info.method.empty() ? std::string("GET") : std::string(info.method), .url = std::string(info.url), .headers = readHeaders(info.headers), .body = std::string(body, info.body.size())};
    request.timeout = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::duration<float>(info.timeout));
    request.maxResponseBytes = info.maxResponseBytes;
    request.confidential = info.confidential;
    return request;
}

Http::Response HttpService::readResponse(const HttpClient::Response& response) {
    const auto* body = reinterpret_cast<const char*>(response.body.data());
    return {.head = {.status = response.status, .url = std::string(response.url), .headers = readHeaders(response.headers), .contentLength = response.body.size()}, .body = std::string(body, response.body.size())};
}

// The two vocabularies name the failures with the same words, besides the `none` of the contract.
HttpClient::Failure HttpService::toFailure(Http::Failure::Code code) {
    return *core::EnumNames<HttpClient::Failure>::fromName(core::EnumNames<Http::Failure::Code>::name(code));
}

} // namespace haylen::net

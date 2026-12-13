module;

module Systic.System.Net.RestClient;

namespace Systic::System::Net::RestClient {
    RestClient::RestClient() : client(nullptr) {}

    RestClient::~RestClient() {
        this->client = nullptr;
    }

    RestClient::RestClient(RestClient&& other) noexcept : client(other.client) {
        other.client = nullptr;
    }

    RestClient& RestClient::operator=(RestClient&& other) noexcept {
        if (this != &other) {
            this->client = other.client;
            other.client = nullptr;
        }
        return *this;
    }
}
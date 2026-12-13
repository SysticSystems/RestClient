module;

#include <string>
#include <map>

export module Systic.System.Net.RestClient:RequestPayload;

export namespace Systic::System::Net::RestClient::Request {
    class RequestPayload {
    private:
        std::map<std::string, std::string> parameters;

    public:
        RequestPayload() = default;
        ~RequestPayload() = default;

        void addData(const std::string& key, const std::string& value) {
            this->parameters[key] = value;
        }

        void removeData(const std::string& key) {
            this->parameters.erase(key);
        }

        [[nodiscard]] std::string toString() const {
            std::string seriliazedData = "";
            for (auto it = this->parameters.begin(); it != this->parameters.end(); ++it) {
                if (it != this->parameters.begin()) {
                    seriliazedData += "&";
                }
                seriliazedData += it->first + "=" + it->second;
            }
            return seriliazedData;
        }

        [[nodiscard]] bool isEmpty() const noexcept {
            return this->parameters.empty();
        }
    };
}
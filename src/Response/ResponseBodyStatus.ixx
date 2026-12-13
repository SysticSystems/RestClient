module;

export module Systic.System.Net.RestClient:ResponseBodyStatus;

export namespace Systic::System::Net::RestClient::Response {
    enum class ResponseBodyStatus {
        Ok,
        Redirect,
        BadRequest,
        AccessDenied,
        NotFound,
        ServerError,
        UnreachableHost,
        Timeout,
        Aborted,
        UnknownError
    };
}
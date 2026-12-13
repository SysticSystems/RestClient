module;

#include <cstddef>
#include <cstdint>
#include <memory>

export module Systic.System.Net.RestClient;

export import :Url;
export import :Headers;
export import :ResponseBodyStatus;
export import :ResponseBody;
export import :Response;
export import :ErrorResponse;
export import :RequestPayload;
export import :Chunk;

/**
 * @Goal Provides HTTP transport operations for interacting with OCI registries and REST endpoints.
 * @RecommendedUsage Instantiate per worker/client context and reuse across OCI manifest/blob calls.
 * @UnrecommendedUsage Do not share a single non-synchronized instance across threads without external locking.
 * @Kind ModuleInterface
 * @Complexity O(1) construction and move
 */
export namespace Systic::System::Net::RestClient {

    /**
     * @Goal Low-level HTTP transport client wrapping an opaque client handle behind a C++23 module interface.
     * @RecommendedUsage Create an instance per execution context and invoke HTTP verbs or streaming push/pull.
     * @UnrecommendedUsage Copying RestClient instances or calling methods concurrently from multiple threads without synchronization.
     * @Kind TransportClient
     * @Complexity O(1) construction and move
     */
    class RestClient final {
    private:
        void* client{nullptr};

    public:
        /**
         * @Goal Initializes a RestClient instance and allocates its underlying opaque transport handle.
         * @RecommendedUsage Construct once per worker or request scope.
         * @UnrecommendedUsage Assuming a default-constructed handle is immediately connected to a specific host.
         * @Kind Constructor
         * @Complexity O(1)
         */
        RestClient();

        /**
         * @Goal Releases the underlying opaque transport handle and associated resources.
         * @RecommendedUsage Rely on deterministic RAII destruction when the client goes out of scope.
         * @UnrecommendedUsage Invoking operations after destruction has begun.
         * @Kind Destructor
         * @Complexity O(1)
         */
        ~RestClient();

        RestClient(const RestClient&) = delete;
        RestClient& operator=(const RestClient&) = delete;

        /**
         * @Goal Moves ownership of the underlying transport handle from another RestClient instance.
         * @RecommendedUsage Use std::move when transferring a RestClient across scopes or containers.
         * @UnrecommendedUsage Using the moved-from RestClient instance except to destroy or reassign it.
         * @Kind MoveConstructor
         * @Complexity O(1)
         */
        RestClient(RestClient&& other) noexcept;

        /**
         * @Goal Replaces this client's transport handle by moving from another RestClient instance.
         * @RecommendedUsage Assign a temporary or std::move(other) to transfer client ownership.
         * @UnrecommendedUsage Reading from other after move assignment without reinitializing.
         * @Kind MoveAssignment
         * @Complexity O(1)
         */
        RestClient& operator=(RestClient&& other) noexcept;

        /**
         * @Goal Executes an HTTP GET request against the target URL.
         * @RecommendedUsage Use to fetch manifests, tags, JSON metadata, or small responses.
         * @UnrecommendedUsage Use pull() instead when streaming large blobs or response bodies incrementally.
         * @Kind Query
         * @Complexity O(N) where N is response size
         */
        [[nodiscard]] std::unique_ptr<Response::Response> get(
            const Request::Url& url,
            const Common::HeadersBag& headers = {}
        ) const;

        /**
         * @Goal Executes an HTTP HEAD request to inspect headers and resource existence without a body.
         * @RecommendedUsage Use to check blob existence, Content-Length, or OCI digest headers cheaply.
         * @UnrecommendedUsage Expecting a response body payload on HEAD responses.
         * @Kind Query
         * @Complexity O(H) where H is response header count
         */
        [[nodiscard]] std::unique_ptr<Response::Response> head(
            const Request::Url& url,
            const Common::HeadersBag& headers = {}
        ) const;

        /**
         * @Goal Executes an HTTP POST request with an optional request payload.
         * @RecommendedUsage Use to initiate OCI upload sessions or submit structured/binary payloads.
         * @UnrecommendedUsage Streaming multi-megabyte or multi-gigabyte payloads in memory; use push() instead.
         * @Kind Action
         * @Complexity O(M + N) where M is payload size and N is response size
         */
        [[nodiscard]] std::unique_ptr<Response::Response> post(
            const Request::Url& url,
            const Request::RequestPayload& payload = {},
            const Common::HeadersBag& headers = {},
            ProgressCallback onProgress = nullptr
        ) const;

        /**
         * @Goal Executes an HTTP PUT request with an optional request payload.
         * @RecommendedUsage Use to upload manifests or complete/finalize resource writes with a known payload.
         * @UnrecommendedUsage Streaming large chunked uploads via ChunkProducer; use push() instead.
         * @Kind Action
         * @Complexity O(M + N) where M is payload size and N is response size
         */
        [[nodiscard]] std::unique_ptr<Response::Response> put(
            const Request::Url& url,
            const Request::RequestPayload& payload = {},
            const Common::HeadersBag& headers = {},
            ProgressCallback onProgress = nullptr
        ) const;

        /**
         * @Goal Executes an HTTP PATCH request for incremental updates or patch payloads.
         * @RecommendedUsage Use for targeted resource updates or incremental patch requests.
         * @UnrecommendedUsage Passing a null/invalid payload when the target endpoint requires a body.
         * @Kind Action
         * @Complexity O(M + N) where M is payload size and N is response size
         */
        [[nodiscard]] std::unique_ptr<Response::Response> patch(
            const Request::Url& url,
            const Request::RequestPayload& payload = {},
            const Common::HeadersBag& headers = {},
            ProgressCallback onProgress = nullptr
        ) const;

        /**
         * @Goal Streams an upload payload in chunks via ChunkProducer without buffering the full stream in memory.
         * @RecommendedUsage Use for streaming OCI blob uploads or large byte streams with totalSize known upfront.
         * @UnrecommendedUsage Passing a null chunkProducer or returning chunks larger than maxChunkSize.
         * @Kind Action
         * @Complexity O(S) where S is total streamed bytes
         */
        [[nodiscard]] std::unique_ptr<Response::Response> push(
            const Request::Url& url,
            std::uint64_t totalSize,
            ChunkProducer chunkProducer,
            const Common::HeadersBag& headers = {},
            ProgressCallback onProgress = nullptr
        ) const;

        /**
         * @Goal Executes an HTTP DELETE request against the target URL.
         * @RecommendedUsage Use to delete manifests, incomplete upload sessions, or removable resources.
         * @UnrecommendedUsage Calling without verifying target repository/digest/session identifiers.
         * @Kind Action
         * @Complexity O(N) where N is response size
         */
        [[nodiscard]] std::unique_ptr<Response::Response> del(
            const Request::Url& url,
            const Common::HeadersBag& headers = {},
            ProgressCallback onProgress = nullptr
        ) const;

        /**
         * @Goal Streams response body chunks incrementally to PullChunkCallback as bytes arrive.
         * @RecommendedUsage Use for downloading large blobs or layers while processing chunks on the fly.
         * @UnrecommendedUsage Retaining the const Chunk* pointer passed to PullChunkCallback after the callback returns.
         * @Kind Query
         * @Complexity O(S) where S is total streamed bytes
         */
        [[nodiscard]] std::unique_ptr<Response::Response> pull(
            const Request::Url& url,
            PullChunkCallback onChunk,
            const Common::HeadersBag& headers = {},
            ProgressCallback onProgress = nullptr
        ) const;
    };

} // namespace Systic::System::Net::RestClient
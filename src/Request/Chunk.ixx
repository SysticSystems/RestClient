module;

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>

export module Systic.System.Net.RestClient:Chunk;


export namespace Systic::System::Net::RestClient {

    /**
     * @Goal Identifies the 8-bit role of a Chunk in a streaming push operation.
     * @RecommendedUsage Pass explicitly to Chunk when constructing data, completed, or abort chunks.
     * @UnrecommendedUsage Casting arbitrary unvalidated values without checking enum members.
     * @Kind EnumClass
     * @Complexity O(1)
     */
    enum class ChunkType : std::uint8_t {
        Data      = 0x01,
        Completed = 0x02,
        Abort     = 0x03
    };

    /**
     * @Goal Carries an explicitly transferred std::unique_ptr<std::byte[]> buffer without copying payload bytes.
     * @RecommendedUsage Pass std::unique_ptr<std::byte[]> via std::move so ownership transfer is explicit.
     * @UnrecommendedUsage Copying Chunk values or accessing the moved-from unique_ptr after construction.
     * @Kind MoveOnlyValueType
     * @Complexity O(1)
     */
    class Chunk final {
    public:
        /**
         * @Goal Constructs a Chunk by taking explicit ownership of a std::unique_ptr<std::byte[]> buffer.
         * @RecommendedUsage Call with std::move(data), byte size, and stream offset.
         * @UnrecommendedUsage Passing a size larger than the allocated buffer or passing a dangling pointer.
         * @Kind Constructor
         * @Complexity O(1)
         */
        explicit Chunk(
            ChunkType type,
            std::unique_ptr<std::byte[]>&& data,
            std::size_t size = 0,
            std::uint64_t offset = 0
        ) noexcept
            : type(type)
            , offset(offset)
            , size(data ? size : 0)
            , data(std::move(data)) {}

        Chunk(const Chunk&) = delete;
        Chunk& operator=(const Chunk&) = delete;

        Chunk(Chunk&&) noexcept = default;
        Chunk& operator=(Chunk&&) noexcept = default;
        ~Chunk() noexcept = default;

        [[nodiscard]] constexpr ChunkType getType() const noexcept {
            return type;
        }

        [[nodiscard]] constexpr std::uint8_t getTypeCode() const noexcept {
            return static_cast<std::uint8_t>(type);
        }

        [[nodiscard]] constexpr std::uint64_t getOffset() const noexcept {
            return offset;
        }

        [[nodiscard]] constexpr std::size_t getSize() const noexcept {
            return size;
        }

        [[nodiscard]] constexpr bool isEmpty() const noexcept {
            return size == 0 || data == nullptr;
        }

        [[nodiscard]] constexpr const std::byte* getData() const noexcept {
            return data.get();
        }

        [[nodiscard]] constexpr std::byte* getData() noexcept {
            return data.get();
        }

        [[nodiscard]] std::unique_ptr<std::byte[]> releaseData() noexcept {
            size = 0;
            return std::move(data);
        }

        [[nodiscard]] constexpr bool isData() const noexcept {
            return type == ChunkType::Data;
        }

        [[nodiscard]] constexpr bool isCompleted() const noexcept {
            return type == ChunkType::Completed;
        }

        [[nodiscard]] constexpr bool isAbort() const noexcept {
            return type == ChunkType::Abort;
        }

    private:
        ChunkType type{ChunkType::Data};
        std::uint64_t offset{0};
        std::size_t size{0};
        std::unique_ptr<std::byte[]> data{nullptr};
    };

    /**
     * @Goal Holds named progress metrics for streaming upload or download operations.
     * @RecommendedUsage Pass to ProgressCallback so callers read named byte counts instead of raw positional integers.
     * @UnrecommendedUsage Treating totalBytes as known when it is negative or zero for unknown stream lengths.
     * @Kind ValueType
     * @Complexity O(1)
     */
    struct TransferProgress final {
        std::int64_t processedBytes{0};
        std::int64_t totalBytes{0};
        std::uint64_t offset{0};
        std::uint64_t chunkIndex{0};
    };

    /**
     * @Goal Produces the next Chunk given the current byte offset, chunk index, and max byte budget.
     * @RecommendedUsage Return a moved Chunk with ChunkType::Data, ChunkType::Completed, or ChunkType::Abort.
     * @UnrecommendedUsage Returning a Data/Completed chunk whose getSize() exceeds maxChunkSize.
     * @Kind CallbackType
     * @Complexity Depends on producer implementation
     */
    using ChunkProducer = std::function<Chunk(
        std::uint64_t offset,
        std::uint64_t chunkIndex,
        std::size_t maxChunkSize
    )>;

    /**
    - @Goal Consumes a read-only Chunk pointer during streaming pull/download operations.
    - @RecommendedUsage Pass a callable that processes or copies chunk data before returning.
    - @UnrecommendedUsage Retaining the const Chunk* pointer after the callback returns.
    - @Kind CallbackType
    - @Complexity Depends on consumer implementation
     */
    using PullChunkCallback = std::function<void(std::unique_ptr<Chunk> chunk)>;

    /**
    - @Goal Reports transfer progress using named byte and chunk metrics.
    - @RecommendedUsage Keep handler lightweight to avoid stalling transfer throughput.
    - @UnrecommendedUsage Performing heavy blocking I/O inside the progress callback.
    - @Kind CallbackType
    - @Complexity Depends on caller implementation
     */
    using ProgressCallback = std::function<void(const TransferProgress& progress)>;
} // namespace Systic::System::Net::RestClient
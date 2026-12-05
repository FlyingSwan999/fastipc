#ifndef FASTIPC_H
#define FASTIPC_H

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string_view>
#include <memory>
#include <chrono>
#include <functional>
#include <atomic>
#include <span>

// --- 跨平台字节序转换封装 ---
namespace fastipc::detail {

constexpr bool is_big_endian() noexcept {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return true;
#else
    return false;
#endif
}

constexpr uint16_t byteswap_u16(uint16_t val) noexcept {
    return static_cast<uint16_t>(((val & 0xFF00U) >> 8U) | ((val & 0x00FFU) << 8U));
}

constexpr uint32_t byteswap_u32(uint32_t val) noexcept {
    return ((val & 0xFF000000UL) >> 24U)
         | ((val & 0x00FF0000UL) >> 8U)
         | ((val & 0x0000FF00UL) << 8U)
         | ((val & 0x000000FFUL) << 24U);
}

constexpr uint64_t byteswap_u64(uint64_t val) noexcept {
    return ((val & 0xFF00000000000000ULL) >> 56U)
         | ((val & 0x00FF000000000000ULL) >> 40U)
         | ((val & 0x0000FF0000000000ULL) >> 24U)
         | ((val & 0x000000FF00000000ULL) >> 8U)
         | ((val & 0x00000000FF000000ULL) << 8U)
         | ((val & 0x0000000000FF0000ULL) << 24U)
         | ((val & 0x000000000000FF00ULL) << 40U)
         | ((val & 0x00000000000000FFULL) << 56U);
}

// host to big-endian
constexpr uint16_t htobe16(uint16_t val) noexcept {
    return is_big_endian() ? val : byteswap_u16(val);
}
constexpr uint32_t htobe32(uint32_t val) noexcept {
    return is_big_endian() ? val : byteswap_u32(val);
}
constexpr uint64_t htobe64(uint64_t val) noexcept {
    return is_big_endian() ? val : byteswap_u64(val);
}

// big-endian to host
constexpr uint16_t be16toh(uint16_t val) noexcept {
    return is_big_endian() ? val : byteswap_u16(val);
}
constexpr uint32_t be32toh(uint32_t val) noexcept {
    return is_big_endian() ? val : byteswap_u32(val);
}
constexpr uint64_t be64toh(uint64_t val) noexcept {
    return is_big_endian() ? val : byteswap_u64(val);
}

} // namespace fastipc::detail

namespace fastipc {
    class IpcClient;
    class IpcServer;
    class IpcMessage;
    class IpcFactory;

    using RequestId = uint32_t;
    using IpcMessagePtr = std::unique_ptr<IpcMessage>;

    enum class IpcErrorCode : uint16_t {
        kSuccess = 0,
        kInvalidParam,
        kNoConnection,
        kServiceNotFound,
        kTimeout,
        kBufferOverflow,
        kSerializationError,
        kDeserializationError,
        kVersionMismatch,
        kPermissionDenied,
        kQueueFull,
        kCancelled,
        kShutdown,
        kRequestFailed,
        kSubscribedAlready,
        kSubscriptionNotFound,
        kMessageTooLarge
    };

    enum class ConnectionState : uint8_t {
        kDisconnected,
        kConnecting,
        kConnected,
        kReconnecting,
        kServiceLost
    };

    enum class MessageType : uint8_t {
        kRequest = 0,
        kResponse,
        kEvent,
        kNotify
    };

    class IpcResult final {
    public:
        explicit IpcResult(IpcErrorCode code) : error_code_(code) {}
        IpcResult(IpcErrorCode code, IpcMessagePtr reply)
            : error_code_(code), reply_(std::move(reply)) {}

        bool IsOK() const noexcept { return error_code_ == IpcErrorCode::kSuccess; }
        IpcErrorCode GetCode() const noexcept { return error_code_; }
        const char* GetDesc() const noexcept {
            switch (error_code_) {
                case IpcErrorCode::kSuccess: return "Success";
                case IpcErrorCode::kInvalidParam: return "Invalid parameter";
                case IpcErrorCode::kNoConnection: return "No connection";
                case IpcErrorCode::kServiceNotFound: return "Service not found";
                case IpcErrorCode::kTimeout: return "Timeout";
                case IpcErrorCode::kBufferOverflow: return "Buffer overflow";
                case IpcErrorCode::kSerializationError: return "Serialization error";
                case IpcErrorCode::kDeserializationError: return "Deserialization error";
                case IpcErrorCode::kVersionMismatch: return "Version mismatch";
                case IpcErrorCode::kPermissionDenied: return "Permission denied";
                case IpcErrorCode::kQueueFull: return "Queue full";
                case IpcErrorCode::kCancelled: return "Cancelled";
                case IpcErrorCode::kShutdown: return "Shutdown";
                case IpcErrorCode::kRequestFailed: return "Request failed";
                case IpcErrorCode::kSubscribedAlready: return "Already subscribed";
                case IpcErrorCode::kSubscriptionNotFound: return "Subscription not found";
                case IpcErrorCode::kMessageTooLarge: return "Message exceeds max size";
                default: return "Unknown error code";
            }
        }

        IpcMessagePtr TakeReply() && { return std::move(reply_); }
        const IpcMessage* GetReply() const noexcept { return reply_.get(); }

    private:
        IpcErrorCode error_code_ = IpcErrorCode::kSuccess;
        IpcMessagePtr reply_;
    };

    class IpcClient
    {
    public:
        using StateCallback = std::function<void(ConnectionState state)>;
        using ResponseCallback = std::function<void(const IpcResult& result)>;
        using EventCallback = std::function<void(IpcMessagePtr event)>;
        IpcClient(const IpcClient&) = delete;
        IpcClient& operator=(const IpcClient&) = delete;
        virtual ~IpcClient() = default;

        virtual IpcErrorCode Connect(std::chrono::milliseconds timeout) noexcept = 0;
        virtual void Shutdown() noexcept = 0;
        virtual void Disconnect() noexcept = 0;

        virtual ConnectionState GetState() const noexcept = 0;
        virtual void SetStateCallback(const StateCallback& callback) noexcept = 0;

        virtual IpcMessagePtr CreateRequest(uint16_t method_id) noexcept = 0;
        virtual IpcResult RequestSync(IpcMessagePtr request, std::chrono::milliseconds timeout) noexcept = 0;
        virtual RequestId RequestAsync(IpcMessagePtr request, std::chrono::milliseconds timeout, const ResponseCallback& callback) noexcept = 0;
        virtual IpcErrorCode CancelRequest(RequestId request_id) noexcept = 0;
        virtual IpcErrorCode SendOneway(IpcMessagePtr msg) noexcept = 0;

        virtual IpcErrorCode Subscribe(uint16_t event_id, const EventCallback& callback) noexcept = 0;
        virtual IpcErrorCode Unsubscribe(uint16_t event_id) noexcept = 0;

    protected:
        IpcClient() = default;
    };

    class IpcServer
    {
    public:
        using RequestHandler = std::function<IpcMessagePtr(IpcMessagePtr request)>;
        using ClientConnectCallback = std::function<void(uint64_t client_id)>;
        using ClientDisconnectCallback = std::function<void(uint64_t client_id)>;
        
        IpcServer(const IpcServer&) = delete;
        IpcServer& operator=(const IpcServer&) = delete;
        virtual ~IpcServer() = default;

        virtual IpcErrorCode Start() noexcept = 0;
        virtual void Shutdown() noexcept = 0;

        virtual void RegisterMethodHandler(uint16_t method_id, const RequestHandler& handler) noexcept = 0;
        virtual IpcMessagePtr CreateEvent(uint16_t event_id) noexcept = 0;
        virtual IpcErrorCode PublishEvent(uint16_t event_id, IpcMessagePtr event_msg) noexcept = 0;
        virtual IpcErrorCode PublishEventToClient(uint64_t client_id, uint16_t event_id, IpcMessagePtr event_msg) noexcept = 0;

        virtual void SetClientConnectCallback(const ClientConnectCallback& callback) noexcept = 0;
        virtual void SetClientDisconnectCallback(const ClientDisconnectCallback& callback) noexcept = 0;
    protected:
        IpcServer() = default;
    };

    class IpcMessage
    {
    public:
        virtual ~IpcMessage() = default;

        // 写入接口，返回错误码，带边界检查
        virtual IpcErrorCode WriteUInt8(uint8_t value) noexcept = 0;
        virtual IpcErrorCode WriteUInt16(uint16_t value) noexcept = 0;
        virtual IpcErrorCode WriteUInt32(uint32_t value) noexcept = 0;
        virtual IpcErrorCode WriteUInt64(uint64_t value) noexcept = 0;
        virtual IpcErrorCode WriteInt8(int8_t value) noexcept = 0;
        virtual IpcErrorCode WriteInt16(int16_t value) noexcept = 0;
        virtual IpcErrorCode WriteInt32(int32_t value) noexcept = 0;
        virtual IpcErrorCode WriteInt64(int64_t value) noexcept = 0;
        virtual IpcErrorCode WriteFloat(float value) noexcept = 0;
        virtual IpcErrorCode WriteDouble(double value) noexcept = 0;
        virtual IpcErrorCode WriteBool(bool value) noexcept = 0;
        virtual IpcErrorCode WriteString(std::string_view value) noexcept = 0;
        virtual IpcErrorCode WriteBytes(std::span<const uint8_t> value) noexcept = 0;

        // 读取接口，返回错误码，带边界检查
        virtual IpcErrorCode ReadUInt8(uint8_t& out) const noexcept = 0;
        virtual IpcErrorCode ReadUInt16(uint16_t& out) const noexcept = 0;
        virtual IpcErrorCode ReadUInt32(uint32_t& out) const noexcept = 0;
        virtual IpcErrorCode ReadUInt64(uint64_t& out) const noexcept = 0;
        virtual IpcErrorCode ReadInt8(int8_t& out) const noexcept = 0;
        virtual IpcErrorCode ReadInt16(int16_t& out) const noexcept = 0;
        virtual IpcErrorCode ReadInt32(int32_t& out) const noexcept = 0;
        virtual IpcErrorCode ReadInt64(int64_t& out) const noexcept = 0;
        virtual IpcErrorCode ReadFloat(float& out) const noexcept = 0;
        virtual IpcErrorCode ReadDouble(double& out) const noexcept = 0;
        virtual IpcErrorCode ReadBool(bool& out) const noexcept = 0;
        virtual IpcErrorCode ReadString(std::string_view& out) const noexcept = 0;
        virtual IpcErrorCode ReadBytes(std::span<const uint8_t>& out) const noexcept = 0;

        // 头部访问
        virtual uint32_t GetRequestId() const noexcept = 0;
        virtual MessageType GetMessageType() const noexcept = 0;
        virtual uint16_t GetMethodId() const noexcept = 0;

        // 缓冲区访问
        virtual std::span<const uint8_t> GetBuffer() const noexcept = 0;
        virtual void Reset() noexcept = 0;
    };

    enum class IpcTransportType : uint8_t {
        kUdsSocket,
        kSharedMemory,
        kDefault
    };

    struct IpcFactoryConfig {
        size_t max_message_size{4096U};
        size_t send_queue_depth{32U};
        size_t message_pool_count{0U};  // 0 = 不使用预分配内存池
        uint8_t interface_version{1U};
    };

    class IpcFactory final
    {
    public:
        explicit IpcFactory(IpcTransportType type = IpcTransportType::kDefault) noexcept 
            : transport_type_(type), config_{} {};

        void SetConfig(const IpcFactoryConfig& config) noexcept { config_ = config; }
        const IpcFactoryConfig& GetConfig() const noexcept { return config_; }
        std::unique_ptr<IpcClient> CreateClient(uint16_t service_id, uint16_t instance_id) noexcept;
        std::unique_ptr<IpcServer> CreateServer(uint16_t service_id, uint16_t instance_id) noexcept;

    private:
        IpcTransportType transport_type_;
        IpcFactoryConfig config_;
    };

}  // namespace fastipc

#endif // FASTIPC_H
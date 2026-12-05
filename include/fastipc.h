#ifndef FASTIPC_H
#define FASTIPC_H

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string_view>
#include <string>
#include <vector>
#include <memory>
#include <chrono>
#include <functional>
#include <atomic>
#include <span>

// --- 跨平台字节序转换封装 ---
#if defined(__linux__) || defined(__QNXNTO__) || defined(__ANDROID__)
    #include <endian.h>
    // Linux/QNX/Android 原生支持 htobe16, htobe32, htobe64, be16toh, be32toh, be64toh
#elif defined(__APPLE__)
    #include <libkern/OSByteOrder.h>
    #define htobe16(x) OSSwapHostToBigInt16(x)
    #define htobe32(x) OSSwapHostToBigInt32(x)
    #define htobe64(x) OSSwapHostToBigInt64(x)
    #define be16toh(x) OSSwapBigToHostInt16(x)
    #define be32toh(x) OSSwapBigToHostInt32(x)
    #define be64toh(x) OSSwapBigToHostInt64(x)
#elif defined(_WIN32)
    #include <stdlib.h>
    // Windows 默认是小端，所以转大端就是直接字节反转
    #define htobe16(x) _byteswap_ushort(x)
    #define htobe32(x) _byteswap_ulong(x)
    #define htobe64(x) _byteswap_uint64(x)
    #define be16toh(x) _byteswap_ushort(x)
    #define be32toh(x) _byteswap_ulong(x)
    #define be64toh(x) _byteswap_uint64(x)
#else
    #error "Unsupported platform for byte order conversion"
#endif

namespace fastipc {
    class IpcClient;
    class IpcServer;
    class IpcMessage;
    class IpcFactory;

    using RequestId = uint32_t;
    using IpcMessagePtr = std::unique_ptr<IpcMessage>;
    using IpcTask = std::function<void()>;
    using IpcResultCallback = std::function<void(const IpcResult&)>;
    using IpcMessageCallback = std::function<void(const IpcMessage&)>;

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
        kRequestFailed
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
        virtual void DisConnect() noexcept = 0;

        virtual ConnectionState GetState() const noexcept = 0;
        virtual void SetStateCallback(const StateCallback& callback) noexcept = 0;

        virtual IpcMessagePtr CreateRequest(uint16_t method_id) noexcept = 0;
        virtual IpcResult RequestSync(IpcMessagePtr request, std::chrono::milliseconds timeout) noexcept = 0;
        virtual RequestId RequestAsync(IpcMessagePtr request, std::chrono::milliseconds timeout, const ResponseCallback& callback) noexcept = 0;
        virtual IpcErrorCode CancelRequest(RequestId request_id) noexcept = 0;
        virtual IpcErrorCode SendOneway(IpcMessagePtr msg) noexcept = 0;

        virtual IpcErrorCode Subscribe(uint16_t event_id, const EventCallback& callback) noexcept = 0;
        virtual IpcErrorCode UnSubscribe(uint16_t event_id) noexcept = 0;

    protected:
        IpcClient() = default;
    };

    class IpcServer
    {
    public:
        using RequestHandler = std::function<IpcMessagePtr(IpcMessagePtr request)>;
        using ClientConnectCallback = std::function<void(uint64_t client_id)>;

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

    enum class IpcTransportType {
        kUdsSocket,
        kSharedMemory,
        kSomeIp,
        kDefault
    };

    class IpcFactory final
    {
    public:
        explicit IpcFactory(const IpcTransportType& type = IpcTransportType::kDefault) noexcept : transport_type_(type) {};
        std::unique_ptr<IpcClient> CreateClient(uint16_t service_id, uint16_t instance_id) noexcept;
        std::unique_ptr<IpcServer> CreateServer(uint16_t service_id, uint16_t instance_id) noexcept;

    private:
        IpcTransportType transport_type_;
    };

}  // namespace fastipc

#endif // FASTIPC_H
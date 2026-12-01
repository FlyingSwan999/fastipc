#ifndef FASTIPC_H
#define FASTIPC_H

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string_view>
#include <string>
#include <vector>
#include <memory>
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
    class IpcResult;
    class IpcClient;
    class IpcServer;
    class IpcMessage;
    class IpcFactory;

    using IpcTask = std::function<void()>;
    using IpcResultCallback = std::function<void(const IpcResult&)>;
    using IpcMessageCallback = std::function<void(const IpcMessage&)>;

    enum class IpcErrorCode {
        kSuccess = 0,
        kNoConnection,
        kRequestFailed,
        kTimeout
    };

    class IpcResult final {
    public:
        explicit IpcResult(IpcErrorCode error) : error_(error) {}
        IpcResult() {}
        IpcResult(IpcErrorCode error, const std::string& desc)
            : error_(error), desc_(desc) {}
        IpcResult(IpcErrorCode error, const std::string& desc, 
            const std::shared_ptr<IpcMessage>& msg)
            : error_(error), desc_(desc), msg_(msg) {}
        bool IsResultOK() const;
        bool IsReplyOK() const;
        IpcErrorCode GetErrorCode() const;
        const std::string& GetDesc() const;
        const std::shared_ptr<IpcMessage>& GetReply() const;

    private:
        IpcErrorCode error_ = IpcErrorCode::kSuccess;
        std::string desc_;
        std::shared_ptr<IpcMessage> msg_;
    };

    class IpcClient
    {
    public:
        using StatusCallback = std::function<void(bool status)>;
        IpcClient(const std::string& service_name, const StatusCallback& callback);
        IpcClient(const IpcClient&) = delete;
        IpcClient& operator=(const IpcClient&) = delete;
        virtual ~IpcClient() {}
        virtual void Shutdown() = 0;
        virtual bool Connect() = 0;
        virtual std::shared_ptr<IpcMessage> CreateRequestMessage(const std::string& request_name) = 0;
        virtual IpcResult RequestSync(const std::shared_ptr<IpcMessage>& msg, int timeout_msec) = 0;
        virtual void RequestAsync(const std::shared_ptr<IpcMessage>& msg, int timeout_msec, const IpcResultCallback& callback) = 0;
        virtual IpcResult SendMessage(const std::shared_ptr<IpcMessage>& msg) = 0;
        virtual bool Subscribe(const std::string& topic_name, const IpcMessageCallback& callback) = 0;
        virtual bool UnSubscribe(const std::string& topic_name) = 0;

    protected:
        std::string service_name_;
        StatusCallback status_callback_;
        std::atomic_bool is_connected_{false};
        std::atomic_bool is_shutdown_{false};
    };

    class IpcServer
    {
    public:
        using IpcMessagePtr = std::shared_ptr<IpcMessage>;
        using RequestCallback = std::function<bool(const IpcMessagePtr&)>;
        
        explicit IpcServer(const std::string& service_name);
        IpcServer(const IpcServer&) = delete;
        IpcServer& operator=(const IpcServer&) = delete;

        virtual ~IpcServer() {}
        virtual bool Publish(const RequestCallback& callback) = 0;
        virtual void Shutdown() = 0;
        virtual bool SendMessage(const IpcMessagePtr& msg) = 0;
        virtual IpcMessagePtr CreateNotifyMessage(const std::string& msg_name) = 0;
        virtual IpcMessagePtr CreateReplyMessage(const std::string& req_name) = 0;

    protected:
        std::string service_name_;
        RequestCallback request_callback_;
    };

    class IpcMessage
    {
    public:
        virtual ~IpcMessage() = default;

        void WriteUInt8(uint8_t value) {
        }

        void WriteUInt16(uint16_t value) {
        }

        void WriteUInt32(uint32_t value) {
        }

        void WriteUInt64(uint64_t value) {
        }

        void WriteInt8(int8_t value) {
        }

        void WriteInt16(int16_t value) {
        }

        void WriteInt32(int32_t value) {
        }

        void WriteInt64(int64_t value) {
        }

        void WriteString(std::string_view value) {
        }

        void WriteBytes(std::span<const uint8_t> value) {
        }

        void WriteFloat(float value) {
        }

        void WriteDouble(double value) {
        }

        void WriteBool(bool value) {
        }

        uint8_t ReadUInt8() {
            return 0;
        }

        uint16_t ReadUInt16() {
            return 0;
        }

        uint32_t ReadUInt32() {
            return 0;
        }

        uint64_t ReadUInt64() {
            return 0;
        }

        int8_t ReadInt8() {
            return 0;
        }

        int16_t ReadInt16() {
            return 0;
        }

        int32_t ReadInt32() {
            return 0;
        }

        int64_t ReadInt64() {
            return 0;
        }

        std::string_view ReadString() {
            return {};
        }

        std::span<const uint8_t> ReadBytes() {
            return {};
        }

        float ReadFloat() {
            return 0.0f;
        }

        double ReadDouble() {
            return 0.0;
        }

        bool ReadBool() {
            return false;
        }

        std::span<const uint8_t> GetBuffer() const {
            return {};
        }

        void LoadBuffer(const std::span<const uint8_t>& data) {
        }
    };

    class IpcFactory final
    {
    public:
        enum class IpcType
        {
            kDefault = 0,
            kHybrid,
            kSocket
        };

        explicit IpcFactory(const IpcType& type = IpcType::kDefault);
        std::shared_ptr<IpcClient> CreateIpcClient(const std::string& service_name, const IpcClient::StatusCallback& callback = nullptr) noexcept;
        std::shared_ptr<IpcServer> CreateIpcServer(const std::string& service_name) noexcept;

    private:
        IpcType ipc_type_;
    };

}  // namespace fastipc

#endif // FASTIPC_H
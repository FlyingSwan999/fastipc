#ifndef IPC_MESSAGE_IMPL_H
#define IPC_MESSAGE_IMPL_H

#include "fastipc.h"
#include <vector>
#include <cstdint>

namespace fastipc::impl {

class IpcMessageImpl : public IpcMessage
{
public:
    // 构造：capacity 是缓冲区最大容量（对应 max_message_size）
    explicit IpcMessageImpl(size_t capacity);
    ~IpcMessageImpl() override = default;

    // 禁止拷贝
    IpcMessageImpl(const IpcMessageImpl&) = delete;
    IpcMessageImpl& operator=(const IpcMessageImpl&) = delete;

    // 填充头部（框架内部调用，创建请求/事件时设置）
    void SetHeader(uint32_t request_id, MessageType msg_type,
                   uint16_t method_id, uint8_t if_version) noexcept;

    // IpcMessage 接口实现
    IpcErrorCode WriteUInt8(uint8_t value) noexcept override;
    IpcErrorCode WriteUInt16(uint16_t value) noexcept override;
    IpcErrorCode WriteUInt32(uint32_t value) noexcept override;
    IpcErrorCode WriteUInt64(uint64_t value) noexcept override;
    IpcErrorCode WriteInt8(int8_t value) noexcept override;
    IpcErrorCode WriteInt16(int16_t value) noexcept override;
    IpcErrorCode WriteInt32(int32_t value) noexcept override;
    IpcErrorCode WriteInt64(int64_t value) noexcept override;
    IpcErrorCode WriteFloat(float value) noexcept override;
    IpcErrorCode WriteDouble(double value) noexcept override;
    IpcErrorCode WriteBool(bool value) noexcept override;
    IpcErrorCode WriteString(std::string_view value) noexcept override;
    IpcErrorCode WriteBytes(std::span<const uint8_t> value) noexcept override;

    IpcErrorCode ReadUInt8(uint8_t& out) const noexcept override;
    IpcErrorCode ReadUInt16(uint16_t& out) const noexcept override;
    IpcErrorCode ReadUInt32(uint32_t& out) const noexcept override;
    IpcErrorCode ReadUInt64(uint64_t& out) const noexcept override;
    IpcErrorCode ReadInt8(int8_t& out) const noexcept override;
    IpcErrorCode ReadInt16(int16_t& out) const noexcept override;
    IpcErrorCode ReadInt32(int32_t& out) const noexcept override;
    IpcErrorCode ReadInt64(int64_t& out) const noexcept override;
    IpcErrorCode ReadFloat(float& out) const noexcept override;
    IpcErrorCode ReadDouble(double& out) const noexcept override;
    IpcErrorCode ReadBool(bool& out) const noexcept override;
    IpcErrorCode ReadString(std::string_view& out) const noexcept override;
    IpcErrorCode ReadBytes(std::span<const uint8_t>& out) const noexcept override;

    uint32_t GetRequestId() const noexcept override;
    MessageType GetMessageType() const noexcept override;
    uint16_t GetMethodId() const noexcept override;
    uint8_t GetInterfaceVersion() const noexcept override;

    std::span<const uint8_t> GetBuffer() const noexcept override;
    void Reset() noexcept override;

    // 框架内部：直接替换原始 buffer（接收报文时使用）
    IpcErrorCode ReplaceBuffer(std::span<const uint8_t> raw) noexcept;

private:
    // 头部存储
    uint32_t request_id_{0};
    MessageType msg_type_{MessageType::kNotify};
    uint16_t method_id_{0};
    uint8_t if_version_{0};

    // 载荷缓冲区
    std::vector<uint8_t> buf_;
    mutable size_t write_pos_{0};
    mutable size_t read_pos_{0};

    // 内部辅助
    IpcErrorCode EnsureWrite(size_t need) const noexcept;
};

} // namespace fastipc::impl

#endif // IPC_MESSAGE_IMPL_H

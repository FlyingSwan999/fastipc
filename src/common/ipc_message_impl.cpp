#include "ipc_message_impl.h"
#include <cstring>
#include <bit>

namespace fastipc::impl {

using namespace fastipc::detail;

IpcMessageImpl::IpcMessageImpl(size_t capacity)
    : buf_(capacity, 0U)
{
}

void IpcMessageImpl::SetHeader(uint32_t request_id, MessageType msg_type,
                              uint16_t method_id, uint8_t if_version) noexcept
{
    request_id_ = request_id;
    msg_type_ = msg_type;
    method_id_ = method_id;
    if_version_ = if_version;
}

IpcErrorCode IpcMessageImpl::EnsureWrite(size_t need) const noexcept
{
    if (write_pos_ + need > buf_.size())
    {
        return IpcErrorCode::kBufferOverflow;
    }
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::WriteUInt8(uint8_t value) noexcept
{
    auto ret = EnsureWrite(1U);
    if (ret != IpcErrorCode::kSuccess) return ret;
    buf_[write_pos_++] = value;
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::WriteUInt16(uint16_t value) noexcept
{
    auto ret = EnsureWrite(2U);
    if (ret != IpcErrorCode::kSuccess) return ret;
    uint16_t be = htobe16(value);
    std::memcpy(&buf_[write_pos_], &be, 2U);
    write_pos_ += 2U;
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::WriteUInt32(uint32_t value) noexcept
{
    auto ret = EnsureWrite(4U);
    if (ret != IpcErrorCode::kSuccess) return ret;
    uint32_t be = htobe32(value);
    std::memcpy(&buf_[write_pos_], &be, 4U);
    write_pos_ += 4U;
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::WriteUInt64(uint64_t value) noexcept
{
    auto ret = EnsureWrite(8U);
    if (ret != IpcErrorCode::kSuccess) return ret;
    uint64_t be = htobe64(value);
    std::memcpy(&buf_[write_pos_], &be, 8U);
    write_pos_ += 8U;
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::WriteInt8(int8_t value) noexcept
{
    return WriteUInt8(static_cast<uint8_t>(value));
}

IpcErrorCode IpcMessageImpl::WriteInt16(int16_t value) noexcept
{
    return WriteUInt16(static_cast<uint16_t>(value));
}

IpcErrorCode IpcMessageImpl::WriteInt32(int32_t value) noexcept
{
    return WriteUInt32(static_cast<uint32_t>(value));
}

IpcErrorCode IpcMessageImpl::WriteInt64(int64_t value) noexcept
{
    return WriteUInt64(static_cast<uint64_t>(value));
}

IpcErrorCode IpcMessageImpl::WriteFloat(float value) noexcept
{
    static_assert(sizeof(float) == sizeof(uint32_t));
    uint32_t bits = std::bit_cast<uint32_t>(value);
    return WriteUInt32(bits);
}

IpcErrorCode IpcMessageImpl::WriteDouble(double value) noexcept
{
    static_assert(sizeof(double) == sizeof(uint64_t));
    uint64_t bits = std::bit_cast<uint64_t>(value);
    return WriteUInt64(bits);
}

IpcErrorCode IpcMessageImpl::WriteBool(bool value) noexcept
{
    return WriteUInt8(value ? 1U : 0U);
}

IpcErrorCode IpcMessageImpl::WriteString(std::string_view value) noexcept
{
    // 先写长度（uint16），再写内容
    if (value.size() > 0xFFFFU)
    {
        return IpcErrorCode::kBufferOverflow;
    }
    auto ret = WriteUInt16(static_cast<uint16_t>(value.size()));
    if (ret != IpcErrorCode::kSuccess) return ret;
    ret = EnsureWrite(value.size());
    if (ret != IpcErrorCode::kSuccess) return ret;
    std::memcpy(&buf_[write_pos_], value.data(), value.size());
    write_pos_ += value.size();
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::WriteBytes(std::span<const uint8_t> value) noexcept
{
    auto ret = EnsureWrite(value.size());
    if (ret != IpcErrorCode::kSuccess) return ret;
    std::memcpy(&buf_[write_pos_], value.data(), value.size());
    write_pos_ += value.size();
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::ReadUInt8(uint8_t& out) const noexcept
{
    if (read_pos_ + 1U > write_pos_)
        return IpcErrorCode::kDeserializationError;
    out = buf_[read_pos_++];
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::ReadUInt16(uint16_t& out) const noexcept
{
    if (read_pos_ + 2U > write_pos_)
        return IpcErrorCode::kDeserializationError;
    uint16_t be;
    std::memcpy(&be, &buf_[read_pos_], 2U);
    read_pos_ += 2U;
    out = be16toh(be);
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::ReadUInt32(uint32_t& out) const noexcept
{
    if (read_pos_ + 4U > write_pos_)
        return IpcErrorCode::kDeserializationError;
    uint32_t be;
    std::memcpy(&be, &buf_[read_pos_], 4U);
    read_pos_ += 4U;
    out = be32toh(be);
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::ReadUInt64(uint64_t& out) const noexcept
{
    if (read_pos_ + 8U > write_pos_)
        return IpcErrorCode::kDeserializationError;
    uint64_t be;
    std::memcpy(&be, &buf_[read_pos_], 8U);
    read_pos_ += 8U;
    out = be64toh(be);
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::ReadInt8(int8_t& out) const noexcept
{
    uint8_t u;
    auto rc = ReadUInt8(u);
    out = static_cast<int8_t>(u);
    return rc;
}

IpcErrorCode IpcMessageImpl::ReadInt16(int16_t& out) const noexcept
{
    uint16_t u;
    auto rc = ReadUInt16(u);
    out = static_cast<int16_t>(u);
    return rc;
}

IpcErrorCode IpcMessageImpl::ReadInt32(int32_t& out) const noexcept
{
    uint32_t u;
    auto rc = ReadUInt32(u);
    out = static_cast<int32_t>(u);
    return rc;
}

IpcErrorCode IpcMessageImpl::ReadInt64(int64_t& out) const noexcept
{
    uint64_t u;
    auto rc = ReadUInt64(u);
    out = static_cast<int64_t>(u);
    return rc;
}

IpcErrorCode IpcMessageImpl::ReadFloat(float& out) const noexcept
{
    uint32_t bits;
    auto rc = ReadUInt32(bits);
    if (rc != IpcErrorCode::kSuccess) return rc;
    out = std::bit_cast<float>(bits);
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::ReadDouble(double& out) const noexcept
{
    uint64_t bits;
    auto rc = ReadUInt64(bits);
    if (rc != IpcErrorCode::kSuccess) return rc;
    out = std::bit_cast<double>(bits);
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::ReadBool(bool& out) const noexcept
{
    uint8_t v;
    auto rc = ReadUInt8(v);
    out = (v != 0U);
    return rc;
}

IpcErrorCode IpcMessageImpl::ReadString(std::string_view& out) const noexcept
{
    uint16_t len = 0;
    auto rc = ReadUInt16(len);
    if (rc != IpcErrorCode::kSuccess) return rc;
    if (read_pos_ + len > write_pos_)
        return IpcErrorCode::kDeserializationError;
    out = std::string_view(reinterpret_cast<const char*>(&buf_[read_pos_]), len);
    read_pos_ += len;
    return IpcErrorCode::kSuccess;
}

IpcErrorCode IpcMessageImpl::ReadBytes(std::span<const uint8_t>& out) const noexcept
{
    out = std::span<const uint8_t>(buf_.data(), write_pos_);
    return IpcErrorCode::kSuccess;
}

uint32_t IpcMessageImpl::GetRequestId() const noexcept
{
    return request_id_;
}

MessageType IpcMessageImpl::GetMessageType() const noexcept
{
    return msg_type_;
}

uint16_t IpcMessageImpl::GetMethodId() const noexcept
{
    return method_id_;
}

uint8_t IpcMessageImpl::GetInterfaceVersion() const noexcept
{
    return if_version_;
}

std::span<const uint8_t> IpcMessageImpl::GetBuffer() const noexcept
{
    return std::span<const uint8_t>(buf_.data(), write_pos_);
}

void IpcMessageImpl::Reset() noexcept
{
    write_pos_ = 0U;
    read_pos_ = 0U;
    // 头部保留，由上层在新建/复用消息时重新 SetHeader
}

IpcErrorCode IpcMessageImpl::ReplaceBuffer(std::span<const uint8_t> raw) noexcept
{
    if (raw.size() > buf_.size())
        return IpcErrorCode::kBufferOverflow;
    std::memcpy(buf_.data(), raw.data(), raw.size());
    write_pos_ = raw.size();
    read_pos_ = 0U;
    return IpcErrorCode::kSuccess;
}

} // namespace fastipc::impl

#include <MJQ/Platform/FileSystem.h>

#include <MJQ/Platform/PlatformError.h>

#include <cstdint>
#include <cstring>
#include <limits>

namespace MJQ::Platform
{
namespace
{
constexpr const char* kEmptyString = "";

struct DefaultAllocatorHolder
{
    static Core::SystemAllocator s_instance;
};

Core::SystemAllocator DefaultAllocatorHolder::s_instance;

[[nodiscard]] Core::Allocator* ResolveAllocator(Core::Allocator* allocator) noexcept
{
    return allocator != nullptr ? allocator : &DefaultAllocatorHolder::s_instance;
}

[[nodiscard]] bool IsValidUtf8Sequence(std::string_view text, bool forbidNullByte) noexcept
{
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(text.data());
    const std::size_t length = text.size();
    std::size_t i = 0U;
    while (i < length)
    {
        const std::uint8_t lead = bytes[i];
        if (forbidNullByte && lead == 0U)
        {
            return false;
        }
        if (lead <= 0x7FU)
        {
            ++i;
            continue;
        }
        if (lead >= 0xC2U && lead <= 0xDFU)
        {
            if (i + 1U >= length)
            {
                return false;
            }
            const std::uint8_t b1 = bytes[i + 1U];
            if ((b1 & 0xC0U) != 0x80U)
            {
                return false;
            }
            i += 2U;
            continue;
        }
        if (lead >= 0xE0U && lead <= 0xEFU)
        {
            if (i + 2U >= length)
            {
                return false;
            }
            const std::uint8_t b1 = bytes[i + 1U];
            const std::uint8_t b2 = bytes[i + 2U];
            if ((b1 & 0xC0U) != 0x80U || (b2 & 0xC0U) != 0x80U)
            {
                return false;
            }
            if (lead == 0xE0U && b1 < 0xA0U)
            {
                return false;
            }
            if (lead == 0xEDU && b1 >= 0xA0U)
            {
                return false;
            }
            i += 3U;
            continue;
        }
        if (lead >= 0xF0U && lead <= 0xF4U)
        {
            if (i + 3U >= length)
            {
                return false;
            }
            const std::uint8_t b1 = bytes[i + 1U];
            const std::uint8_t b2 = bytes[i + 2U];
            const std::uint8_t b3 = bytes[i + 3U];
            if ((b1 & 0xC0U) != 0x80U || (b2 & 0xC0U) != 0x80U || (b3 & 0xC0U) != 0x80U)
            {
                return false;
            }
            if (lead == 0xF0U && b1 < 0x90U)
            {
                return false;
            }
            if (lead == 0xF4U && b1 > 0x8FU)
            {
                return false;
            }
            i += 4U;
            continue;
        }
        return false;
    }
    return true;
}

[[nodiscard]] bool IsAsciiAlpha(char ch) noexcept
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

[[nodiscard]] bool IsSlash(char ch) noexcept
{
    return ch == '/' || ch == '\\';
}

struct TempCharBuffer
{
    char* data = nullptr;
    std::size_t size = 0U;
    std::size_t capacity = 0U;
    Core::Allocator* allocator = nullptr;

    ~TempCharBuffer() noexcept
    {
        if (data != nullptr && allocator != nullptr)
        {
            allocator->Deallocate(data, capacity, alignof(std::max_align_t));
        }
    }

    TempCharBuffer() noexcept = default;
    TempCharBuffer(const TempCharBuffer&) = delete;
    TempCharBuffer& operator=(const TempCharBuffer&) = delete;
    TempCharBuffer(TempCharBuffer&&) = delete;
    TempCharBuffer& operator=(TempCharBuffer&&) = delete;

    [[nodiscard]] bool Reserve(std::size_t needed, Core::Allocator* alloc) noexcept
    {
        if (data != nullptr && needed <= capacity)
        {
            return true;
        }
        std::size_t newCap = capacity == 0U ? 256U : capacity;
        while (newCap < needed)
        {
            if (newCap > (std::numeric_limits<std::size_t>::max() / 2U))
            {
                newCap = needed;
                break;
            }
            newCap *= 2U;
        }
        void* raw = alloc->Allocate(newCap, alignof(std::max_align_t));
        if (raw == nullptr)
        {
            return false;
        }
        auto* next = static_cast<char*>(raw);
        if (data != nullptr && size > 0U)
        {
            std::memcpy(next, data, size);
        }
        if (data != nullptr && allocator != nullptr)
        {
            allocator->Deallocate(data, capacity, alignof(std::max_align_t));
        }
        data = next;
        capacity = newCap;
        allocator = alloc;
        return true;
    }

    [[nodiscard]] bool AppendChar(char ch, Core::Allocator* alloc) noexcept
    {
        if (!Reserve(size + 1U, alloc) || data == nullptr)
        {
            return false;
        }
        data[size] = ch;
        ++size;
        return true;
    }

    [[nodiscard]] bool AppendView(std::string_view view, Core::Allocator* alloc) noexcept
    {
        if (view.empty())
        {
            return true;
        }
        if (size > std::numeric_limits<std::size_t>::max() - view.size())
        {
            return false;
        }
        if (!Reserve(size + view.size(), alloc) || data == nullptr)
        {
            return false;
        }
        std::memcpy(data + size, view.data(), view.size());
        size += view.size();
        return true;
    }

    [[nodiscard]] std::string_view View() const noexcept
    {
        return data != nullptr ? std::string_view{data, size} : std::string_view{};
    }
};

struct SegmentRange
{
    std::size_t offset = 0U;
    std::size_t length = 0U;
};

struct TempSegmentStack
{
    SegmentRange* data = nullptr;
    std::size_t count = 0U;
    std::size_t capacity = 0U;
    Core::Allocator* allocator = nullptr;

    ~TempSegmentStack() noexcept
    {
        if (data != nullptr && allocator != nullptr)
        {
            allocator->Deallocate(data, capacity * sizeof(SegmentRange), alignof(std::max_align_t));
        }
    }

    TempSegmentStack() noexcept = default;
    TempSegmentStack(const TempSegmentStack&) = delete;
    TempSegmentStack& operator=(const TempSegmentStack&) = delete;
    TempSegmentStack(TempSegmentStack&&) = delete;
    TempSegmentStack& operator=(TempSegmentStack&&) = delete;

    [[nodiscard]] bool Push(SegmentRange seg, Core::Allocator* alloc) noexcept
    {
        if (count == capacity)
        {
            const std::size_t newCap = capacity == 0U ? 32U : capacity * 2U;
            if (newCap > std::numeric_limits<std::size_t>::max() / sizeof(SegmentRange))
            {
                return false;
            }
            void* raw = alloc->Allocate(newCap * sizeof(SegmentRange), alignof(std::max_align_t));
            if (raw == nullptr)
            {
                return false;
            }
            auto* next = static_cast<SegmentRange*>(raw);
            if (data != nullptr && count > 0U)
            {
                std::memcpy(next, data, count * sizeof(SegmentRange));
            }
            if (data != nullptr && allocator != nullptr)
            {
                allocator->Deallocate(data, capacity * sizeof(SegmentRange), alignof(std::max_align_t));
            }
            data = next;
            capacity = newCap;
            allocator = alloc;
        }
        data[count] = seg;
        ++count;
        return true;
    }
};

[[nodiscard]] bool IsParentSegment(std::string_view buffer, SegmentRange seg) noexcept
{
    return seg.length == 2U && buffer[seg.offset] == '.' && buffer[seg.offset + 1U] == '.';
}
} // namespace

ByteBuffer::~ByteBuffer() noexcept
{
    Clear();
}

ByteBuffer::ByteBuffer(ByteBuffer&& other) noexcept
    : m_data(other.m_data), m_size(other.m_size), m_capacity(other.m_capacity), m_allocator(other.m_allocator)
{
    other.m_data = nullptr;
    other.m_size = 0U;
    other.m_capacity = 0U;
    other.m_allocator = nullptr;
}

ByteBuffer& ByteBuffer::operator=(ByteBuffer&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }
    Clear();
    m_data = other.m_data;
    m_size = other.m_size;
    m_capacity = other.m_capacity;
    m_allocator = other.m_allocator;
    other.m_data = nullptr;
    other.m_size = 0U;
    other.m_capacity = 0U;
    other.m_allocator = nullptr;
    return *this;
}

Core::Result<ByteBuffer> ByteBuffer::Allocate(std::size_t sizeBytes, Core::Allocator* allocator) noexcept
{
    if (sizeBytes == 0U)
    {
        return ByteBuffer{};
    }
    if (sizeBytes > std::numeric_limits<std::size_t>::max() - 1U)
    {
        return MakePlatformError(PlatformError::FileTooLarge);
    }
    Core::Allocator* resolved = ResolveAllocator(allocator);
    const std::size_t capacity = sizeBytes + 1U;
    void* raw = resolved->Allocate(capacity, kAlignment);
    if (raw == nullptr)
    {
        return Core::MakeError(Core::ErrorCode::OutOfMemory);
    }
    ByteBuffer result;
    result.m_data = static_cast<std::byte*>(raw);
    result.m_size = sizeBytes;
    result.m_capacity = capacity;
    result.m_allocator = resolved;
    result.m_data[sizeBytes] = std::byte{0};
    return result;
}

Core::Result<ByteBuffer> ByteBuffer::FromBytes(std::span<const std::byte> data, Core::Allocator* allocator) noexcept
{
    if (data.empty())
    {
        return ByteBuffer{};
    }
    auto bufferResult = Allocate(data.size(), allocator);
    if (bufferResult.HasError())
    {
        return bufferResult;
    }
    ByteBuffer buffer = std::move(bufferResult.Value());
    std::memcpy(buffer.m_data, data.data(), data.size());
    buffer.m_data[data.size()] = std::byte{0};
    return buffer;
}

void ByteBuffer::Clear() noexcept
{
    if (m_data != nullptr && m_allocator != nullptr)
    {
        m_allocator->Deallocate(m_data, m_capacity, kAlignment);
    }
    m_data = nullptr;
    m_size = 0U;
    m_capacity = 0U;
    m_allocator = nullptr;
}

std::byte* ByteBuffer::Data() noexcept
{
    return m_data;
}

const std::byte* ByteBuffer::Data() const noexcept
{
    return m_data;
}

const char* ByteBuffer::AsCString() const noexcept
{
    if (m_data == nullptr)
    {
        return kEmptyString;
    }
    return reinterpret_cast<const char*>(m_data);
}

std::size_t ByteBuffer::Size() const noexcept
{
    return m_size;
}

std::size_t ByteBuffer::Capacity() const noexcept
{
    return m_capacity;
}

bool ByteBuffer::IsEmpty() const noexcept
{
    return m_size == 0U;
}

Utf8String::~Utf8String() noexcept
{
    Clear();
}

Utf8String::Utf8String(Utf8String&& other) noexcept
    : m_data(other.m_data), m_size(other.m_size), m_capacity(other.m_capacity), m_allocator(other.m_allocator)
{
    other.m_data = nullptr;
    other.m_size = 0U;
    other.m_capacity = 0U;
    other.m_allocator = nullptr;
}

Utf8String& Utf8String::operator=(Utf8String&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }
    Clear();
    m_data = other.m_data;
    m_size = other.m_size;
    m_capacity = other.m_capacity;
    m_allocator = other.m_allocator;
    other.m_data = nullptr;
    other.m_size = 0U;
    other.m_capacity = 0U;
    other.m_allocator = nullptr;
    return *this;
}

Core::Result<Utf8String> Utf8String::FromView(std::string_view text, Core::Allocator* allocator) noexcept
{
    if (!IsValidUtf8Sequence(text, false))
    {
        return MakePlatformError(PlatformError::InvalidUtf8Path);
    }
    if (text.empty())
    {
        return Utf8String{};
    }
    if (text.size() > std::numeric_limits<std::size_t>::max() - 1U)
    {
        return MakePlatformError(PlatformError::FileTooLarge);
    }
    Core::Allocator* resolved = ResolveAllocator(allocator);
    const std::size_t capacity = text.size() + 1U;
    void* raw = resolved->Allocate(capacity, kAlignment);
    if (raw == nullptr)
    {
        return Core::MakeError(Core::ErrorCode::OutOfMemory);
    }
    Utf8String result;
    result.m_data = static_cast<char*>(raw);
    result.m_size = text.size();
    result.m_capacity = capacity;
    result.m_allocator = resolved;
    std::memcpy(result.m_data, text.data(), text.size());
    result.m_data[text.size()] = '\0';
    return result;
}

Core::Result<Utf8String> Utf8String::Clone(Core::Allocator* allocator) const noexcept
{
    return FromView(std::string_view{CStr(), m_size}, allocator);
}

void Utf8String::Clear() noexcept
{
    if (m_data != nullptr && m_allocator != nullptr)
    {
        m_allocator->Deallocate(m_data, m_capacity, kAlignment);
    }
    m_data = nullptr;
    m_size = 0U;
    m_capacity = 0U;
    m_allocator = nullptr;
}

const char* Utf8String::CStr() const noexcept
{
    return m_data != nullptr ? m_data : kEmptyString;
}

const char* Utf8String::Data() const noexcept
{
    return CStr();
}

std::size_t Utf8String::Size() const noexcept
{
    return m_size;
}

std::size_t Utf8String::Capacity() const noexcept
{
    return m_capacity;
}

bool Utf8String::IsEmpty() const noexcept
{
    return m_size == 0U;
}

namespace FileSystem
{
bool IsAbsolutePath(std::string_view path) noexcept
{
    if (path.empty())
    {
        return false;
    }
    if (path.size() >= 2U && IsAsciiAlpha(path[0]) && path[1] == ':')
    {
        return path.size() >= 3U && IsSlash(path[2]);
    }
    return IsSlash(path[0]);
}

Core::Result<Utf8String> NormalizePath(std::string_view path, Core::Allocator* allocator) noexcept
{
    if (!IsValidUtf8Sequence(path, true))
    {
        return MakePlatformError(PlatformError::InvalidUtf8Path);
    }
    if (path.empty())
    {
        return Utf8String{};
    }

    Core::Allocator* resolved = ResolveAllocator(allocator);
    TempCharBuffer converted;
    if (!converted.Reserve(path.size(), resolved))
    {
        return Core::MakeError(Core::ErrorCode::OutOfMemory);
    }
    for (char ch : path)
    {
        if (!converted.AppendChar(ch == '\\' ? '/' : ch, resolved))
        {
            return Core::MakeError(Core::ErrorCode::OutOfMemory);
        }
    }

    const std::string_view view = converted.View();
    std::size_t cursor = 0U;
    bool hasRootSlash = false;
    TempCharBuffer prefix;

    // Handle extended prefix (//?/ or //./), UNC (//server/share), drive root (C:/), or leading slash (/).
    if (view.size() >= 2U && IsAsciiAlpha(view[0]) && view[1] == ':')
    {
        if (!prefix.AppendView(view.substr(0U, 2U), resolved))
        {
            return Core::MakeError(Core::ErrorCode::OutOfMemory);
        }
        cursor = 2U;
        if (cursor < view.size() && view[cursor] == '/')
        {
            hasRootSlash = true;
            while (cursor < view.size() && view[cursor] == '/')
            {
                ++cursor;
            }
        }
    }
    else if (view.size() >= 2U && view[0] == '/' && view[1] == '/')
    {
        if (!prefix.AppendView("//", resolved))
        {
            return Core::MakeError(Core::ErrorCode::OutOfMemory);
        }
        cursor = 2U;
        while (cursor < view.size() && view[cursor] == '/')
        {
            ++cursor;
        }
        const std::size_t serverStart = cursor;
        while (cursor < view.size() && view[cursor] != '/')
        {
            ++cursor;
        }
        if (cursor > serverStart)
        {
            if (!prefix.AppendView(view.substr(serverStart, cursor - serverStart), resolved))
            {
                return Core::MakeError(Core::ErrorCode::OutOfMemory);
            }
            if (cursor < view.size() && view[cursor] == '/')
            {
                while (cursor < view.size() && view[cursor] == '/')
                {
                    ++cursor;
                }
                const std::size_t shareStart = cursor;
                while (cursor < view.size() && view[cursor] != '/')
                {
                    ++cursor;
                }
                if (cursor > shareStart)
                {
                    if (!prefix.AppendChar('/', resolved) ||
                        !prefix.AppendView(view.substr(shareStart, cursor - shareStart), resolved))
                    {
                        return Core::MakeError(Core::ErrorCode::OutOfMemory);
                    }
                    hasRootSlash = true;
                }
            }
        }
        while (cursor < view.size() && view[cursor] == '/')
        {
            ++cursor;
        }
    }
    else if (view[0] == '/')
    {
        hasRootSlash = true;
        while (cursor < view.size() && view[cursor] == '/')
        {
            ++cursor;
        }
    }

    TempSegmentStack segments;
    while (cursor < view.size())
    {
        while (cursor < view.size() && view[cursor] == '/')
        {
            ++cursor;
        }
        if (cursor >= view.size())
        {
            break;
        }
        const std::size_t segStart = cursor;
        while (cursor < view.size() && view[cursor] != '/')
        {
            ++cursor;
        }
        const SegmentRange seg{.offset = segStart, .length = cursor - segStart};
        if (seg.length == 1U && view[seg.offset] == '.')
        {
            continue;
        }
        if (IsParentSegment(view, seg))
        {
            if (segments.count > 0U && !IsParentSegment(view, segments.data[segments.count - 1U]))
            {
                --segments.count;
            }
            else if (!hasRootSlash)
            {
                if (!segments.Push(seg, resolved))
                {
                    return Core::MakeError(Core::ErrorCode::OutOfMemory);
                }
            }
            continue;
        }
        if (!segments.Push(seg, resolved))
        {
            return Core::MakeError(Core::ErrorCode::OutOfMemory);
        }
    }

    TempCharBuffer output;
    if (!output.AppendView(prefix.View(), resolved))
    {
        return Core::MakeError(Core::ErrorCode::OutOfMemory);
    }
    if (hasRootSlash && !output.AppendChar('/', resolved))
    {
        return Core::MakeError(Core::ErrorCode::OutOfMemory);
    }
    for (std::size_t idx = 0U; idx < segments.count; ++idx)
    {
        if (idx > 0U && !output.AppendChar('/', resolved))
        {
            return Core::MakeError(Core::ErrorCode::OutOfMemory);
        }
        const SegmentRange seg = segments.data[idx];
        if (!output.AppendView(view.substr(seg.offset, seg.length), resolved))
        {
            return Core::MakeError(Core::ErrorCode::OutOfMemory);
        }
    }

    if (output.size == 0U && !hasRootSlash)
    {
        return Utf8String::FromView(".", resolved);
    }
    return Utf8String::FromView(output.View(), resolved);
}

Core::Result<Utf8String> JoinPath(std::string_view lhs, std::string_view rhs, Core::Allocator* allocator) noexcept
{
    if (!IsValidUtf8Sequence(lhs, true) || !IsValidUtf8Sequence(rhs, true))
    {
        return MakePlatformError(PlatformError::InvalidUtf8Path);
    }
    if (rhs.empty())
    {
        return NormalizePath(lhs, allocator);
    }
    if (lhs.empty() || IsAbsolutePath(rhs))
    {
        return NormalizePath(rhs, allocator);
    }
    Core::Allocator* resolved = ResolveAllocator(allocator);
    TempCharBuffer combined;
    if (!combined.AppendView(lhs, resolved))
    {
        return Core::MakeError(Core::ErrorCode::OutOfMemory);
    }
    if (!IsSlash(lhs.back()) && !combined.AppendChar('/', resolved))
    {
        return Core::MakeError(Core::ErrorCode::OutOfMemory);
    }
    if (!combined.AppendView(rhs, resolved))
    {
        return Core::MakeError(Core::ErrorCode::OutOfMemory);
    }
    return NormalizePath(combined.View(), resolved);
}

[[nodiscard]] bool IsUncShareRoot(std::string_view view) noexcept
{
    if (view.size() < 5U || view[0] != '/' || view[1] != '/' || view.back() != '/')
    {
        return false;
    }
    const std::size_t firstSlash = view.find('/', 2U);
    return firstSlash != std::string_view::npos && firstSlash > 2U && firstSlash + 1U < view.size() - 1U &&
           view.find('/', firstSlash + 1U) == view.size() - 1U;
}

Core::Result<Utf8String> GetParentPath(std::string_view path, Core::Allocator* allocator) noexcept
{
    auto normResult = NormalizePath(path, allocator);
    if (normResult.HasError())
    {
        return normResult;
    }
    const Utf8String normalized = std::move(normResult.Value());
    const std::string_view view{normalized.CStr(), normalized.Size()};
    if (view.empty())
    {
        return Utf8String{};
    }
    if (view == "/" || (view.size() == 3U && IsAsciiAlpha(view[0]) && view[1] == ':' && view[2] == '/') ||
        IsUncShareRoot(view))
    {
        return normalized.Clone(allocator);
    }
    const std::size_t lastSlash = view.find_last_of('/');
    if (lastSlash == std::string_view::npos)
    {
        return Utf8String{};
    }
    if (lastSlash == 0U)
    {
        return Utf8String::FromView("/", allocator);
    }
    if (lastSlash == 2U && IsAsciiAlpha(view[0]) && view[1] == ':')
    {
        return Utf8String::FromView(view.substr(0U, 3U), allocator);
    }
    return Utf8String::FromView(view.substr(0U, lastSlash), allocator);
}

Core::Result<Utf8String> GetFilename(std::string_view path, Core::Allocator* allocator) noexcept
{
    auto normResult = NormalizePath(path, allocator);
    if (normResult.HasError())
    {
        return normResult;
    }
    const Utf8String normalized = std::move(normResult.Value());
    const std::string_view view{normalized.CStr(), normalized.Size()};
    if (view.empty() || view == "/" ||
        (view.size() == 3U && IsAsciiAlpha(view[0]) && view[1] == ':' && view[2] == '/') || IsUncShareRoot(view))
    {
        return Utf8String{};
    }
    const std::size_t lastSlash = view.find_last_of('/');
    if (lastSlash == std::string_view::npos)
    {
        return normalized.Clone(allocator);
    }
    return Utf8String::FromView(view.substr(lastSlash + 1U), allocator);
}

Core::Result<Utf8String> GetExtension(std::string_view path, Core::Allocator* allocator) noexcept
{
    auto nameResult = GetFilename(path, allocator);
    if (nameResult.HasError())
    {
        return nameResult;
    }
    const Utf8String filename = std::move(nameResult.Value());
    const std::string_view view{filename.CStr(), filename.Size()};
    if (view.empty() || view == "." || view == "..")
    {
        return Utf8String{};
    }
    const std::size_t dotPos = view.find_last_of('.');
    if (dotPos == std::string_view::npos || dotPos == 0U)
    {
        return Utf8String{};
    }
    return Utf8String::FromView(view.substr(dotPos), allocator);
}
} // namespace FileSystem
} // namespace MJQ::Platform

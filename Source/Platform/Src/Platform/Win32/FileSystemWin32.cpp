#include <MJQ/Platform/FileSystem.h>
#include <MJQ/Platform/PlatformError.h>

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>

namespace MJQ::Platform::FileSystem
{
namespace
{
constexpr std::size_t kStackWideCapacity = 260U;
constexpr std::size_t kLongPathThreshold = 248U;
constexpr DWORD kMaxIoChunkBytes = 64U * 1024U * 1024U;
constexpr std::uint64_t kWindowsToUnixEpochTicks = 116444736000000000ULL;
constexpr std::uint64_t kNsPerFileTimeTick = 100ULL;

[[nodiscard]] Core::Allocator* GetInternalAllocator() noexcept
{
    static Core::SystemAllocator internalAllocator;
    return &internalAllocator;
}

struct WidePath
{
    wchar_t stack[kStackWideCapacity]{};
    wchar_t* heap = nullptr;
    std::size_t heapCapacity = 0U;
    std::size_t length = 0U;

    ~WidePath() noexcept
    {
        if (heap != nullptr)
        {
            GetInternalAllocator()->Deallocate(heap, heapCapacity * sizeof(wchar_t), alignof(std::max_align_t));
        }
    }

    WidePath() noexcept = default;
    WidePath(const WidePath&) = delete;
    WidePath& operator=(const WidePath&) = delete;
    WidePath(WidePath&&) = delete;
    WidePath& operator=(WidePath&&) = delete;

    [[nodiscard]] const wchar_t* Data() const noexcept
    {
        return heap != nullptr ? heap : stack;
    }

    [[nodiscard]] wchar_t* MutableData() noexcept
    {
        return heap != nullptr ? heap : stack;
    }

    [[nodiscard]] bool AllocateHeap(std::size_t count) noexcept
    {
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(wchar_t))
        {
            return false;
        }
        void* raw = GetInternalAllocator()->Allocate(count * sizeof(wchar_t), alignof(std::max_align_t));
        if (raw == nullptr)
        {
            return false;
        }
        if (heap != nullptr)
        {
            GetInternalAllocator()->Deallocate(heap, heapCapacity * sizeof(wchar_t), alignof(std::max_align_t));
        }
        heap = static_cast<wchar_t*>(raw);
        heapCapacity = count;
        return true;
    }
};

[[nodiscard]] bool HasExtendedPrefix(const wchar_t* path, std::size_t len) noexcept
{
    if (len < 4U)
    {
        return false;
    }
    return path[0] == L'\\' && path[1] == L'\\' && (path[2] == L'?' || path[2] == L'.') && path[3] == L'\\';
}

[[nodiscard]] Core::Error MapWin32Error(DWORD err) noexcept
{
    switch (err)
    {
        case ERROR_FILE_NOT_FOUND:
        case ERROR_PATH_NOT_FOUND:
            return Core::MakeError(Core::ErrorCode::NotFound);
        case ERROR_ACCESS_DENIED:
        case ERROR_SHARING_VIOLATION:
        case ERROR_LOCK_VIOLATION:
            return MakePlatformError(PlatformError::AccessDenied);
        case ERROR_DIRECTORY:
            return MakePlatformError(PlatformError::NotADirectory);
        case ERROR_NO_UNICODE_TRANSLATION:
            return MakePlatformError(PlatformError::InvalidUtf8Path);
        default:
            return Core::MakeError(Core::ErrorCode::IoFailure);
    }
}

[[nodiscard]] bool ConvertUtf8ToWidePath(std::string_view utf8, WidePath& outPath, Core::Error& outError) noexcept
{
    if (utf8.empty())
    {
        outError = Core::MakeError(Core::ErrorCode::InvalidArgument);
        return false;
    }
    if (utf8.find('\0') != std::string_view::npos)
    {
        outError = MakePlatformError(PlatformError::InvalidUtf8Path);
        return false;
    }
    if (utf8.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        outError = MakePlatformError(PlatformError::FileTooLarge);
        return false;
    }

    const int srcLen = static_cast<int>(utf8.size());
    const int needed = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, &utf8.front(), srcLen, nullptr, 0);
    if (needed <= 0)
    {
        outError = MakePlatformError(PlatformError::InvalidUtf8Path);
        return false;
    }

    WidePath raw;
    const std::size_t rawCount = static_cast<std::size_t>(needed) + 1U;
    if (rawCount > kStackWideCapacity)
    {
        if (!raw.AllocateHeap(rawCount))
        {
            outError = Core::MakeError(Core::ErrorCode::OutOfMemory);
            return false;
        }
    }
    const int written =
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, &utf8.front(), srcLen, raw.MutableData(), needed);
    if (written <= 0)
    {
        outError = MakePlatformError(PlatformError::InvalidUtf8Path);
        return false;
    }
    raw.MutableData()[written] = L'\0';
    raw.length = static_cast<std::size_t>(written);

    for (std::size_t i = 0U; i < raw.length; ++i)
    {
        if (raw.MutableData()[i] == L'/')
        {
            raw.MutableData()[i] = L'\\';
        }
    }

    // Fast path for normal-length paths or paths that already carry an extended prefix.
    if (raw.length < kLongPathThreshold || HasExtendedPrefix(raw.Data(), raw.length))
    {
        if (raw.length + 1U <= kStackWideCapacity)
        {
            std::memcpy(outPath.stack, raw.Data(), (raw.length + 1U) * sizeof(wchar_t));
            outPath.length = raw.length;
            return true;
        }
        if (!outPath.AllocateHeap(raw.length + 1U))
        {
            outError = Core::MakeError(Core::ErrorCode::OutOfMemory);
            return false;
        }
        std::memcpy(outPath.heap, raw.Data(), (raw.length + 1U) * sizeof(wchar_t));
        outPath.length = raw.length;
        return true;
    }

    // Long path (>= 248 UTF-16 code units): resolve via GetFullPathNameW and prepend \\?\ or \\?\UNC\.
    const DWORD fullNeeded = GetFullPathNameW(raw.Data(), 0U, nullptr, nullptr);
    if (fullNeeded == 0U)
    {
        outError = MapWin32Error(GetLastError());
        return false;
    }

    WidePath fullPath;
    if (static_cast<std::size_t>(fullNeeded) > kStackWideCapacity)
    {
        if (!fullPath.AllocateHeap(static_cast<std::size_t>(fullNeeded)))
        {
            outError = Core::MakeError(Core::ErrorCode::OutOfMemory);
            return false;
        }
    }
    const DWORD fullLen = GetFullPathNameW(raw.Data(), fullNeeded, fullPath.MutableData(), nullptr);
    if (fullLen == 0U || fullLen >= fullNeeded)
    {
        outError = MapWin32Error(GetLastError());
        return false;
    }
    fullPath.length = static_cast<std::size_t>(fullLen);

    const bool isUnc = fullPath.length >= 2U && fullPath.Data()[0] == L'\\' && fullPath.Data()[1] == L'\\';
    if (HasExtendedPrefix(fullPath.Data(), fullPath.length))
    {
        if (!outPath.AllocateHeap(fullPath.length + 1U))
        {
            outError = Core::MakeError(Core::ErrorCode::OutOfMemory);
            return false;
        }
        std::memcpy(outPath.heap, fullPath.Data(), (fullPath.length + 1U) * sizeof(wchar_t));
        outPath.length = fullPath.length;
        return true;
    }

    const wchar_t* prefix = isUnc ? L"\\\\?\\UNC\\" : L"\\\\?\\";
    const std::size_t prefixLen = isUnc ? 8U : 4U;
    const std::size_t srcOffset = isUnc ? 2U : 0U;
    const std::size_t bodyLen = fullPath.length - srcOffset;
    const std::size_t finalLen = prefixLen + bodyLen;

    if (!outPath.AllocateHeap(finalLen + 1U))
    {
        outError = Core::MakeError(Core::ErrorCode::OutOfMemory);
        return false;
    }
    std::memcpy(outPath.heap, prefix, prefixLen * sizeof(wchar_t));
    std::memcpy(outPath.heap + prefixLen, fullPath.Data() + srcOffset, bodyLen * sizeof(wchar_t));
    outPath.heap[finalLen] = L'\0';
    outPath.length = finalLen;
    return true;
}

[[nodiscard]] Core::Result<Utf8String> ConvertWideToUtf8(const wchar_t* wide, std::size_t wideLen,
                                                         Core::Allocator* allocator) noexcept
{
    if (wideLen == 0U)
    {
        return Utf8String{};
    }
    if (wideLen > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        return MakePlatformError(PlatformError::FileTooLarge);
    }
    const int needed = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, static_cast<int>(wideLen), nullptr, 0,
                                           nullptr, nullptr);
    if (needed <= 0)
    {
        return MakePlatformError(PlatformError::InvalidUtf8Path);
    }

    auto bufferResult = ByteBuffer::Allocate(static_cast<std::size_t>(needed), GetInternalAllocator());
    if (bufferResult.HasError())
    {
        return bufferResult.GetError();
    }
    ByteBuffer temp = std::move(bufferResult.Value());
    const int written = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, static_cast<int>(wideLen),
                                            reinterpret_cast<char*>(temp.Data()), needed, nullptr, nullptr);
    if (written <= 0)
    {
        return MakePlatformError(PlatformError::InvalidUtf8Path);
    }
    return NormalizePath(std::string_view{temp.AsCString(), static_cast<std::size_t>(written)}, allocator);
}

[[nodiscard]] std::uint64_t FileTimeToUnixNs(const FILETIME& ft) noexcept
{
    const std::uint64_t ticks =
        (static_cast<std::uint64_t>(ft.dwHighDateTime) << 32U) | static_cast<std::uint64_t>(ft.dwLowDateTime);
    if (ticks <= kWindowsToUnixEpochTicks)
    {
        return 0U;
    }
    return (ticks - kWindowsToUnixEpochTicks) * kNsPerFileTimeTick;
}

struct ScopedHandle
{
    HANDLE handle = INVALID_HANDLE_VALUE;

    ~ScopedHandle() noexcept
    {
        if (handle != INVALID_HANDLE_VALUE)
        {
            CloseHandle(handle);
        }
    }

    ScopedHandle() noexcept = default;
    explicit ScopedHandle(HANDLE value) noexcept : handle(value) {}
    ScopedHandle(const ScopedHandle&) = delete;
    ScopedHandle& operator=(const ScopedHandle&) = delete;
    ScopedHandle(ScopedHandle&&) = delete;
    ScopedHandle& operator=(ScopedHandle&&) = delete;
};

[[nodiscard]] bool HasExtendedUncPrefix(const wchar_t* path, std::size_t length) noexcept
{
    return length >= 8U && HasExtendedPrefix(path, length) && (path[4] == L'U' || path[4] == L'u') &&
           (path[5] == L'N' || path[5] == L'n') && (path[6] == L'C' || path[6] == L'c') && path[7] == L'\\';
}

[[nodiscard]] std::size_t SkipUncServerAndShare(const wchar_t* path, std::size_t length, std::size_t start) noexcept
{
    // Skip <server>\<share>[\] after \\ or \\?\UNC\.
    std::size_t cursor = start;
    while (cursor < length && path[cursor] != L'\\')
    {
        ++cursor;
    }
    if (cursor < length)
    {
        ++cursor;
    }
    while (cursor < length && path[cursor] != L'\\')
    {
        ++cursor;
    }
    if (cursor < length)
    {
        ++cursor;
    }
    return cursor;
}

[[nodiscard]] std::size_t GetCreateDirectoryStartIndex(const wchar_t* path, std::size_t length) noexcept
{
    if (HasExtendedUncPrefix(path, length))
    {
        return SkipUncServerAndShare(path, length, 8U);
    }
    if (length >= 7U && HasExtendedPrefix(path, length) && path[5] == L':' && path[6] == L'\\')
    {
        return 7U;
    }
    if (length >= 3U && path[1] == L':' && path[2] == L'\\')
    {
        return 3U;
    }
    if (length >= 2U && path[0] == L'\\' && path[1] == L'\\')
    {
        return SkipUncServerAndShare(path, length, 2U);
    }
    return 1U;
}
} // namespace

Core::Result<FileStat> QueryFileStat(std::string_view path) noexcept
{
    WidePath widePath;
    Core::Error convertError;
    if (!ConvertUtf8ToWidePath(path, widePath, convertError))
    {
        return convertError;
    }

    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (GetFileAttributesExW(widePath.Data(), GetFileExInfoStandard, &data) == FALSE)
    {
        return MapWin32Error(GetLastError());
    }

    FileStat stat;
    stat.exists = true;
    stat.isDirectory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U;
    stat.sizeBytes =
        stat.isDirectory
            ? 0U
            : ((static_cast<std::uint64_t>(data.nFileSizeHigh) << 32U) | static_cast<std::uint64_t>(data.nFileSizeLow));
    stat.modifiedTimeNs = FileTimeToUnixNs(data.ftLastWriteTime);
    return stat;
}

bool Exists(std::string_view path) noexcept
{
    const auto result = QueryFileStat(path);
    return result.HasValue() && result.Value().exists;
}

bool IsFile(std::string_view path) noexcept
{
    const auto result = QueryFileStat(path);
    return result.HasValue() && result.Value().exists && !result.Value().isDirectory;
}

bool IsDirectory(std::string_view path) noexcept
{
    const auto result = QueryFileStat(path);
    return result.HasValue() && result.Value().exists && result.Value().isDirectory;
}

Core::Result<ByteBuffer> ReadFileBytes(std::string_view path, Core::Allocator* allocator) noexcept
{
    WidePath widePath;
    Core::Error convertError;
    if (!ConvertUtf8ToWidePath(path, widePath, convertError))
    {
        return convertError;
    }

    const DWORD attrs = GetFileAttributesW(widePath.Data());
    if (attrs == INVALID_FILE_ATTRIBUTES)
    {
        return MapWin32Error(GetLastError());
    }
    if ((attrs & FILE_ATTRIBUTE_DIRECTORY) != 0U)
    {
        return MakePlatformError(PlatformError::IsDirectory);
    }

    ScopedHandle file{CreateFileW(widePath.Data(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (file.handle == INVALID_HANDLE_VALUE)
    {
        return MapWin32Error(GetLastError());
    }

    LARGE_INTEGER fileSize{};
    if (GetFileSizeEx(file.handle, &fileSize) == FALSE || fileSize.QuadPart < 0)
    {
        return MapWin32Error(GetLastError());
    }
    const auto totalBytes = static_cast<std::uint64_t>(fileSize.QuadPart);
    if (totalBytes == 0U)
    {
        return ByteBuffer{};
    }
    if (totalBytes > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max() - 1U))
    {
        return MakePlatformError(PlatformError::FileTooLarge);
    }

    auto bufferResult = ByteBuffer::Allocate(static_cast<std::size_t>(totalBytes), allocator);
    if (bufferResult.HasError())
    {
        return bufferResult;
    }
    ByteBuffer buffer = std::move(bufferResult.Value());

    std::uint64_t offset = 0U;
    while (offset < totalBytes)
    {
        const std::uint64_t remaining = totalBytes - offset;
        const DWORD chunk = static_cast<DWORD>(std::min<std::uint64_t>(remaining, kMaxIoChunkBytes));
        DWORD bytesRead = 0U;
        if (ReadFile(file.handle, buffer.Data() + offset, chunk, &bytesRead, nullptr) == FALSE)
        {
            return MapWin32Error(GetLastError());
        }
        if (bytesRead == 0U)
        {
            return Core::MakeError(Core::ErrorCode::IoFailure);
        }
        offset += bytesRead;
    }
    buffer.Data()[buffer.Size()] = std::byte{0};
    return buffer;
}

Core::Result<Utf8String> ReadFileText(std::string_view path, Core::Allocator* allocator) noexcept
{
    auto bytesResult = ReadFileBytes(path, GetInternalAllocator());
    if (bytesResult.HasError())
    {
        return bytesResult.GetError();
    }
    const ByteBuffer bytes = std::move(bytesResult.Value());
    if (bytes.IsEmpty())
    {
        return Utf8String{};
    }
    std::string_view view{bytes.AsCString(), bytes.Size()};
    // Strip optional leading 3-byte UTF-8 BOM (0xEF 0xBB 0xBF).
    if (view.size() >= 3U && static_cast<std::uint8_t>(view[0]) == 0xEFU &&
        static_cast<std::uint8_t>(view[1]) == 0xBBU && static_cast<std::uint8_t>(view[2]) == 0xBFU)
    {
        view.remove_prefix(3U);
    }
    return Utf8String::FromView(view, allocator);
}

Core::Result<void> WriteFileBytes(std::string_view path, std::span<const std::byte> data) noexcept
{
    WidePath widePath;
    Core::Error convertError;
    if (!ConvertUtf8ToWidePath(path, widePath, convertError))
    {
        return convertError;
    }

    const DWORD attrs = GetFileAttributesW(widePath.Data());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0U)
    {
        return MakePlatformError(PlatformError::IsDirectory);
    }

    ScopedHandle file{
        CreateFileW(widePath.Data(), GENERIC_WRITE, 0U, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (file.handle == INVALID_HANDLE_VALUE)
    {
        return MapWin32Error(GetLastError());
    }

    std::size_t offset = 0U;
    while (offset < data.size())
    {
        const std::size_t remaining = data.size() - offset;
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(remaining, kMaxIoChunkBytes));
        DWORD bytesWritten = 0U;
        if (WriteFile(file.handle, data.data() + offset, chunk, &bytesWritten, nullptr) == FALSE ||
            bytesWritten != chunk)
        {
            return MapWin32Error(GetLastError());
        }
        offset += bytesWritten;
    }
    return Core::Result<void>{};
}

Core::Result<void> WriteFileText(std::string_view path, std::string_view text) noexcept
{
    const auto* bytes = reinterpret_cast<const std::byte*>(text.data());
    return WriteFileBytes(path, std::span<const std::byte>{bytes, text.size()});
}

Core::Result<void> CreateDirectories(std::string_view path) noexcept
{
    WidePath widePath;
    Core::Error convertError;
    if (!ConvertUtf8ToWidePath(path, widePath, convertError))
    {
        return convertError;
    }

    wchar_t* mutablePath = widePath.MutableData();
    const DWORD existing = GetFileAttributesW(mutablePath);
    if (existing != INVALID_FILE_ATTRIBUTES)
    {
        if ((existing & FILE_ATTRIBUTE_DIRECTORY) != 0U)
        {
            return Core::Result<void>{};
        }
        return MakePlatformError(PlatformError::NotADirectory);
    }

    const std::size_t startIndex = GetCreateDirectoryStartIndex(mutablePath, widePath.length);
    for (std::size_t i = startIndex; i < widePath.length; ++i)
    {
        if (mutablePath[i] != L'\\')
        {
            continue;
        }
        mutablePath[i] = L'\0';
        const DWORD attrs = GetFileAttributesW(mutablePath);
        if (attrs != INVALID_FILE_ATTRIBUTES)
        {
            if ((attrs & FILE_ATTRIBUTE_DIRECTORY) == 0U)
            {
                mutablePath[i] = L'\\';
                return MakePlatformError(PlatformError::NotADirectory);
            }
        }
        else if (CreateDirectoryW(mutablePath, nullptr) == FALSE)
        {
            const DWORD err = GetLastError();
            if (err != ERROR_ALREADY_EXISTS)
            {
                mutablePath[i] = L'\\';
                if (err == ERROR_ACCESS_DENIED)
                {
                    return MakePlatformError(PlatformError::AccessDenied);
                }
                return MakePlatformError(PlatformError::DirectoryCreationFailed);
            }
            const DWORD checkAttrs = GetFileAttributesW(mutablePath);
            if (checkAttrs == INVALID_FILE_ATTRIBUTES || (checkAttrs & FILE_ATTRIBUTE_DIRECTORY) == 0U)
            {
                mutablePath[i] = L'\\';
                return MakePlatformError(PlatformError::NotADirectory);
            }
        }
        mutablePath[i] = L'\\';
    }

    if (CreateDirectoryW(mutablePath, nullptr) == FALSE)
    {
        const DWORD err = GetLastError();
        if (err == ERROR_ALREADY_EXISTS)
        {
            const DWORD attrs = GetFileAttributesW(mutablePath);
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0U)
            {
                return Core::Result<void>{};
            }
            return MakePlatformError(PlatformError::NotADirectory);
        }
        if (err == ERROR_ACCESS_DENIED)
        {
            return MakePlatformError(PlatformError::AccessDenied);
        }
        return MakePlatformError(PlatformError::DirectoryCreationFailed);
    }
    return Core::Result<void>{};
}

Core::Result<void> RemoveFile(std::string_view path) noexcept
{
    WidePath widePath;
    Core::Error convertError;
    if (!ConvertUtf8ToWidePath(path, widePath, convertError))
    {
        return convertError;
    }

    const DWORD attrs = GetFileAttributesW(widePath.Data());
    if (attrs == INVALID_FILE_ATTRIBUTES)
    {
        return MapWin32Error(GetLastError());
    }
    if ((attrs & FILE_ATTRIBUTE_DIRECTORY) != 0U)
    {
        return MakePlatformError(PlatformError::IsDirectory);
    }

    if (DeleteFileW(widePath.Data()) == FALSE)
    {
        return MapWin32Error(GetLastError());
    }
    return Core::Result<void>{};
}

Core::Result<Utf8String> GetCurrentWorkingDirectory(Core::Allocator* allocator) noexcept
{
    const DWORD needed = GetCurrentDirectoryW(0U, nullptr);
    if (needed == 0U)
    {
        return MapWin32Error(GetLastError());
    }
    WidePath buffer;
    if (static_cast<std::size_t>(needed) > kStackWideCapacity)
    {
        if (!buffer.AllocateHeap(static_cast<std::size_t>(needed)))
        {
            return Core::MakeError(Core::ErrorCode::OutOfMemory);
        }
    }
    const DWORD len = GetCurrentDirectoryW(needed, buffer.MutableData());
    if (len == 0U || len >= needed)
    {
        return MapWin32Error(GetLastError());
    }
    return ConvertWideToUtf8(buffer.Data(), static_cast<std::size_t>(len), allocator);
}

Core::Result<Utf8String> GetExecutableDirectory(Core::Allocator* allocator) noexcept
{
    WidePath buffer;
    std::size_t capacity = kStackWideCapacity;
    for (;;)
    {
        const DWORD copied = GetModuleFileNameW(nullptr, buffer.MutableData(), static_cast<DWORD>(capacity));
        if (copied == 0U)
        {
            return MapWin32Error(GetLastError());
        }
        if (static_cast<std::size_t>(copied) < capacity - 1U)
        {
            Core::SystemAllocator internalAllocator;
            auto fullResult = ConvertWideToUtf8(buffer.Data(), static_cast<std::size_t>(copied), &internalAllocator);
            if (fullResult.HasError())
            {
                return fullResult;
            }
            const Utf8String full = std::move(fullResult.Value());
            return GetParentPath(std::string_view{full.CStr(), full.Size()}, allocator);
        }
        if (capacity >= 32768U)
        {
            return Core::MakeError(Core::ErrorCode::IoFailure);
        }
        capacity *= 2U;
        if (!buffer.AllocateHeap(capacity))
        {
            return Core::MakeError(Core::ErrorCode::OutOfMemory);
        }
    }
}
} // namespace MJQ::Platform::FileSystem

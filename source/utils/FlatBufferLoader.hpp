/**
 * @file    FlatBufferLoader.hpp
 * @brief   Provides verified FlatBuffers binary file loading helpers.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <cstdint>
#include <cstdio>
#include <flatbuffers/flatbuffers.h>
#include <memory>
#include <string>
#include <vector>

namespace aegis::io
{

/**
 * @brief Stateless RAII deleter for std::FILE handles (avoids -Wignored-attributes on decltype(&std::fclose)).
 */
struct FileCloser
{
    void operator()(std::FILE* file) const noexcept
    {
        if (file != nullptr)
        {
            std::fclose(file);
        }
    }
};

using ScopedFile = std::unique_ptr<std::FILE, FileCloser>;

/**
 * @brief Reads a binary file completely into a byte vector.
 *        Platform-independent (works on both NDS FAT/NitroFS and host tests).
 */
inline bool readBinaryFile(const std::string& path, std::vector<std::uint8_t>& out)
{
    if (path.empty())
    {
        return false;
    }

    ScopedFile file(std::fopen(path.c_str(), "rb"));
    if (!file)
    {
        return false;
    }

    if (std::fseek(file.get(), 0, SEEK_END) != 0)
    {
        return false;
    }

    const long size = std::ftell(file.get());
    std::rewind(file.get());

    bool ok = false;
    if (size > 0)
    {
        out.resize(static_cast<std::size_t>(size));
        ok = std::fread(out.data(), 1u, out.size(), file.get()) == out.size();
    }

    if (!ok)
    {
        out.clear();
    }
    return ok;
}

/**
 * @brief Loads and (in debug builds) verifies a FlatBuffers binary file.
 * @tparam RootT     Generated FlatBuffers root table type (e.g., Types::ModelMeta).
 * @tparam VerifyFn  Verify<Root>Buffer function pointer.
 * @param path       Full filesystem path (e.g., "fat:/data/db/assets_db.bin").
 * @param verifyFn   Generated buffer verifier function.
 * @param outBuffer  Owning byte buffer that must stay alive while the returned pointer is used.
 * @return Const pointer to the root FlatBuffers table, or nullptr on error.
 */
template <typename RootT>
inline const RootT* loadFlatBuffer(const std::string& path,
                                   bool (*verifyFn)(flatbuffers::Verifier&),
                                   std::vector<std::uint8_t>& outBuffer)
{
    std::vector<std::uint8_t> tmp;
    if (!readBinaryFile(path, tmp))
    {
        return nullptr;
    }

#ifndef NDEBUG
    flatbuffers::Verifier verifier(tmp.data(), tmp.size());
    if (!verifyFn(verifier))
    {
        return nullptr;
    }
#else
    (void)verifyFn;
#endif

    outBuffer = std::move(tmp);
    return flatbuffers::GetRoot<RootT>(outBuffer.data());
}

} // namespace aegis::io

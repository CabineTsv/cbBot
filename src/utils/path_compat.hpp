#pragma once

#include <Geode/Geode.hpp>
#include <asp/fs/std.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace xdfs {

inline std::filesystem::path toStd(asp::fs::Path const& path) {
    return path.toStdPath().unwrapOrDefault();
}

inline asp::fs::Path toAsp(std::filesystem::path const& path) {
    return asp::fs::Path::fromStdPath(path);
}

inline std::string pathString(std::filesystem::path const& path) {
    return toAsp(path).string();
}

inline geode::Result<std::vector<uint8_t>> readBinary(std::filesystem::path const& path) {
    return geode::utils::file::readBinary(toAsp(path));
}

inline geode::Result<std::string> readString(std::filesystem::path const& path) {
    return geode::utils::file::readString(toAsp(path));
}

template <class Data>
inline geode::Result<> writeBinary(std::filesystem::path const& path, Data const& data) {
    return geode::utils::file::writeBinary(toAsp(path), data);
}

template <class Data>
inline geode::Result<> writeString(std::filesystem::path const& path, Data const& data) {
    return geode::utils::file::writeString(toAsp(path), data);
}

inline geode::Result<void, geode::utils::file::FileError> createDirectoryAll(std::filesystem::path const& path) {
    return geode::utils::file::createDirectoryAll(toAsp(path));
}

inline geode::Result<void, geode::utils::file::FileError> createDirectoryAll(asp::fs::Path const& path) {
    return geode::utils::file::createDirectoryAll(path);
}

inline bool openFolder(std::filesystem::path const& path) {
    return geode::utils::file::openFolder(toAsp(path));
}

inline bool openFolder(asp::fs::Path const& path) {
    return geode::utils::file::openFolder(path);
}

}

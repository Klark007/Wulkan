#pragma once

#include "Exception.h"
#include <fmt/ranges.h>

#include <filesystem>
#include <vector>

using VKW_Path = std::filesystem::path;

template<>
struct fmt::formatter<VKW_Path> : fmt::formatter<std::string>
{
    static auto format(const VKW_Path& p, format_context& ctx) -> decltype(ctx.out())
    {
        return fmt::format_to(ctx.out(), "{}", p.string());
    }
};

inline VKW_Path find_first_existing(const std::vector<VKW_Path>& paths)
{
    for (const VKW_Path& p : paths) {
        if (std::filesystem::exists(p)) {
            return p;
        }
    }

    throw IOException(
        fmt::format("Failed to find any file from list of possibilites: {}", paths),
        __FILE__, __LINE__
    );
}
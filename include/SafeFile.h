#pragma once

#include <filesystem>
#include <string>
#include <system_error>

namespace InfoWidgets::SafeFile
{
    std::error_code write(const std::filesystem::path &path, const std::string &contents);
}

#include "SafeFile.h"

#include <fstream>

namespace InfoWidgets::SafeFile
{
    std::error_code write(const std::filesystem::path &path, const std::string &contents)
    {
        std::error_code error;
        if (path.has_parent_path())
            std::filesystem::create_directories(path.parent_path(), error);
        if (error)
            return error;

        std::filesystem::path temporary = path;
        temporary += ".tmp";
        std::ofstream file(temporary, std::ios::binary);
        if (!file)
            return std::make_error_code(std::errc::permission_denied);
        file << contents;
        file.close();

        if (file.good())
            std::filesystem::rename(temporary, path, error);
        else
            error = std::make_error_code(std::errc::io_error);
        if (error)
        {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
        }
        return error;
    }
}

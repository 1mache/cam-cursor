#include "Utility.hpp"
#include <filesystem>

namespace camcursor
{
const std::string& requirePath(const std::string& path)
{
    assertFatal(std::filesystem::exists(path), "File not found: " + path);
    return path;
}
} // namespace camcursor

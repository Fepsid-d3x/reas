#include "test_common.hpp"

#include <filesystem>
#include <fstream>

namespace reas_test
{

TempFile::TempFile(const std::string &name, const std::string &content)
{
    static int counter = 0;
    std::filesystem::path dir = std::filesystem::temp_directory_path();
    m_path = (dir / ("reas_test_" + std::to_string(++counter) + "_" + name)).string();

    std::ofstream out(m_path, std::ios::binary | std::ios::trunc);
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
}

TempFile::~TempFile()
{
    std::error_code ec;
    std::filesystem::remove(m_path, ec);
}

} // namespace reas_test

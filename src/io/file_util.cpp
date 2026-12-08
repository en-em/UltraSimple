#include "io/file_util.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace ultrasimple::io {

std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("cannot open '" + path.string() + "' for reading");
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (in.bad()) {
        throw std::runtime_error("error while reading '" + path.string() + "'");
    }
    return buffer.str();
}

void write_text_file_atomic(const std::filesystem::path& path, std::string_view text) {
    std::filesystem::path temp = path;
    temp += ".tmp";
    std::error_code ignored;

    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) {
            throw std::runtime_error("cannot open '" + temp.string() + "' for writing");
        }
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        out.flush();
        if (!out) {
            out.close();
            std::filesystem::remove(temp, ignored);
            throw std::runtime_error("error while writing '" + temp.string() + "'");
        }
    }

    std::error_code error;
    std::filesystem::rename(temp, path, error);
    if (error) {
        std::filesystem::remove(path, ignored);
        error.clear();
        std::filesystem::rename(temp, path, error);
    }
    if (error) {
        std::filesystem::remove(temp, ignored);
        throw std::runtime_error("cannot replace '" + path.string() + "': " + error.message());
    }
}

}  // namespace ultrasimple::io

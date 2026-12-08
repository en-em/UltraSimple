#include <filesystem>
#include <string>

#include "io/file_util.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::io;

namespace {

std::filesystem::path scratch_directory(const std::string& name) {
    const auto directory = std::filesystem::temp_directory_path() / ("ultrasimple_test_" + name);
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    return directory;
}

}  // namespace

TEST(a_written_file_reads_back_identically) {
    const auto directory = scratch_directory("roundtrip");
    const auto path = directory / "model.usm";
    const std::string text = "line one\nline two\r\n\tindented \xC3\xA9\n";
    write_text_file_atomic(path, text);
    CHECK(read_text_file(path) == text);
    std::filesystem::remove_all(directory);
}

TEST(writing_replaces_an_existing_file) {
    const auto directory = scratch_directory("replace");
    const auto path = directory / "model.usm";
    write_text_file_atomic(path, "old contents that are longer");
    write_text_file_atomic(path, "new");
    CHECK(read_text_file(path) == "new");
    std::filesystem::remove_all(directory);
}

TEST(writing_leaves_no_temporary_file_behind) {
    const auto directory = scratch_directory("temp");
    const auto path = directory / "model.usm";
    write_text_file_atomic(path, "data");
    CHECK(!std::filesystem::exists(directory / "model.usm.tmp"));
    std::filesystem::remove_all(directory);
}

TEST(an_empty_file_can_be_written_and_read) {
    const auto directory = scratch_directory("empty");
    const auto path = directory / "empty.usm";
    write_text_file_atomic(path, "");
    CHECK(read_text_file(path).empty());
    std::filesystem::remove_all(directory);
}

TEST(reading_a_missing_file_throws_with_the_path) {
    const auto directory = scratch_directory("missing");
    bool caught = false;
    try {
        (void)read_text_file(directory / "nope.usm");
    } catch (const std::runtime_error& error) {
        caught = std::string(error.what()).find("nope.usm") != std::string::npos;
    }
    CHECK(caught);
    std::filesystem::remove_all(directory);
}

TEST(writing_into_a_missing_directory_throws) {
    const auto directory = scratch_directory("nodir");
    bool caught = false;
    try {
        write_text_file_atomic(directory / "no_such_dir" / "m.usm", "x");
    } catch (const std::runtime_error&) {
        caught = true;
    }
    CHECK(caught);
    std::filesystem::remove_all(directory);
}

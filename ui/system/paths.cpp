#include "paths.h"
#include <fstream>

bool mira::read_file(std::string_view path, std::string* contents) {
    contents->clear();
    std::ifstream file(path_of(path), std::ios::binary);
    char part[4096];
    while (file.read(part, sizeof(part)), file.gcount() > 0)
        contents->append(part, (size_t)file.gcount());
    std::error_code error;
    return file.eof() && !file.bad() && !(contents->empty() && std::filesystem::is_directory(path_of(path), error)); // some systems open one
}

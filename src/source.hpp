#pragma once

#include "language.hpp"
#include <filesystem>

namespace senda {
std::vector<Statement> loadScript(const std::filesystem::path& path);
}

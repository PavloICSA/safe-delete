#ifndef UTILS_H
#define UTILS_H

#include <string>
#include <filesystem>
#include <chrono>
#include "types.h"

// Small helpers shared across the project.
std::string generateUUID();
std::filesystem::path getTrashRoot();
void writeMeta(const std::filesystem::path& dir, const TrashItem& item);
TrashItem readMeta(const std::filesystem::path& dir);
std::string getCurrentISOTime();

#endif

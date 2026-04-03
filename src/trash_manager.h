#ifndef TRASH_MANAGER_H
#define TRASH_MANAGER_H

#include <filesystem>
#include <string>
#include <vector>
#include <stdbool.h>
#include "types.h"

// Core trash operations live here.
// This keeps main.cpp clean and makes behavior easier to test or extend.
class TrashManager {
public:
    // Move a file/dir into ~/.safe-trash and return its unique ID.
    static std::string moveToTrash(const std::filesystem::path& src);

    // Read all meta.txt files and return a list of trash items.
    static std::vector<TrashItem> listTrash();

    // Restore by exact ID or a substring of the original path.
    static bool restoreItem(const std::string& query);

    // Purge items older than N days; if days < 0, purge everything.
    static bool purge(int days = -1); 
};

#endif

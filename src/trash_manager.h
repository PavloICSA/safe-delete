#ifndef TRASH_MANAGER_H
#define TRASH_MANAGER_H

#include <filesystem>
#include <string>
#include <vector>
#include <stdbool.h>
#include "types.h"


class TrashManager {
public:
    static std::string moveToTrash(const std::filesystem::path& src);
    static std::vector<TrashItem> listTrash();
    static bool restoreItem(const std::string& query);
    static bool purge(int days = -1); 
};

#endif


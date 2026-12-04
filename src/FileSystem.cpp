#include "FileSystem.h"

#include <algorithm>
#include <string>
#include <vector>

FileSystem::FileSystem() : currentPath_("/") {
    root_.name = "";
}

const std::string& FileSystem::currentPath() const {
    return currentPath_;
}

bool FileSystem::isValidName(const std::string& name) {
    if (name.empty() || name == "." || name == "..") {
        return false;
    }

    for (std::size_t i = 0; i < name.size(); ++i) {
        const char ch = name[i];
        const bool valid = (ch >= 'a' && ch <= 'z') ||
                           (ch >= 'A' && ch <= 'Z') ||
                           (ch >= '0' && ch <= '9') ||
                           ch == '.' || ch == '-' || ch == '_';
        if (!valid) {
            return false;
        }
    }
    return true;
}

std::vector<std::string> FileSystem::splitAbsolutePath(const std::string& path) {
    std::vector<std::string> parts;
    std::size_t index = 0;

    while (index < path.size()) {
        while (index < path.size() && path[index] == '/') {
            ++index;
        }
        if (index >= path.size()) {
            break;
        }

        std::size_t end = index;
        while (end < path.size() && path[end] != '/') {
            ++end;
        }
        parts.push_back(path.substr(index, end - index));
        index = end;
    }
    return parts;
}

std::string FileSystem::buildAbsolutePath(const std::vector<std::string>& parts) {
    if (parts.empty()) {
        return "/";
    }

    std::string result;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        result += "/" + parts[i];
    }
    return result;
}

std::string FileSystem::resolvePath(const std::string& path) const {
    if (path.empty()) {
        throw std::string("Path cannot be empty.");
    }

    std::vector<std::string> parts;
    if (path[0] != '/') {
        parts = splitAbsolutePath(currentPath_);
    }

    std::size_t index = 0;
    while (index < path.size()) {
        while (index < path.size() && path[index] == '/') {
            ++index;
        }
        if (index >= path.size()) {
            break;
        }

        std::size_t end = index;
        while (end < path.size() && path[end] != '/') {
            ++end;
        }
        const std::string part = path.substr(index, end - index);
        if (part == ".") {
            // The current directory does not change.
        } else if (part == "..") {
            if (!parts.empty()) {
                parts.pop_back();
            }
        } else {
            if (!isValidName(part)) {
                throw std::string("Invalid path component: ") + part;
            }
            parts.push_back(part);
        }
        index = end;
    }

    return buildAbsolutePath(parts);
}

Directory* FileSystem::findDirectory(const std::vector<std::string>& parts) {
    Directory* current = &root_;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        bool found = false;
        for (std::size_t j = 0; j < current->directories.size(); ++j) {
            if (current->directories[j].name == parts[i]) {
                current = &current->directories[j];
                found = true;
                break;
            }
        }
        if (!found) {
            return 0;
        }
    }
    return current;
}

const Directory* FileSystem::findDirectory(const std::vector<std::string>& parts) const {
    const Directory* current = &root_;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        bool found = false;
        for (std::size_t j = 0; j < current->directories.size(); ++j) {
            if (current->directories[j].name == parts[i]) {
                current = &current->directories[j];
                found = true;
                break;
            }
        }
        if (!found) {
            return 0;
        }
    }
    return current;
}

File* FileSystem::findFile(const std::string& absolutePath) {
    const std::vector<std::string> parts = splitAbsolutePath(absolutePath);
    if (parts.empty()) {
        return 0;
    }

    std::vector<std::string> parentParts(parts.begin(), parts.end() - 1);
    Directory* parent = findDirectory(parentParts);
    if (parent == 0) {
        return 0;
    }

    for (std::size_t i = 0; i < parent->files.size(); ++i) {
        if (parent->files[i].name == parts.back()) {
            return &parent->files[i];
        }
    }
    return 0;
}

const File* FileSystem::findFile(const std::string& absolutePath) const {
    const std::vector<std::string> parts = splitAbsolutePath(absolutePath);
    if (parts.empty()) {
        return 0;
    }

    std::vector<std::string> parentParts(parts.begin(), parts.end() - 1);
    const Directory* parent = findDirectory(parentParts);
    if (parent == 0) {
        return 0;
    }

    for (std::size_t i = 0; i < parent->files.size(); ++i) {
        if (parent->files[i].name == parts.back()) {
            return &parent->files[i];
        }
    }
    return 0;
}

void FileSystem::changeDirectory(const std::string& path) {
    const std::string absolutePath = resolvePath(path);
    if (!directoryExistsAbsolute(absolutePath)) {
        throw std::string("Directory does not exist: ") + absolutePath;
    }
    currentPath_ = absolutePath;
}

void FileSystem::makeDirectory(const std::string& name) {
    if (!isValidName(name)) {
        throw std::string("Invalid directory name: ") + name;
    }

    Directory* current = findDirectory(splitAbsolutePath(currentPath_));
    if (current == 0) {
        throw std::string("Current directory is unavailable.");
    }

    for (std::size_t i = 0; i < current->directories.size(); ++i) {
        if (current->directories[i].name == name) {
            throw std::string("Directory already exists: ") + name;
        }
    }
    for (std::size_t i = 0; i < current->files.size(); ++i) {
        if (current->files[i].name == name) {
            throw std::string("A file with this name already exists: ") + name;
        }
    }

    Directory directory;
    directory.name = name;
    current->directories.push_back(directory);
}

void FileSystem::touchFile(const std::string& name) {
    if (!isValidName(name)) {
        throw std::string("Invalid file name: ") + name;
    }

    Directory* current = findDirectory(splitAbsolutePath(currentPath_));
    if (current == 0) {
        throw std::string("Current directory is unavailable.");
    }

    for (std::size_t i = 0; i < current->directories.size(); ++i) {
        if (current->directories[i].name == name) {
            throw std::string("A directory with this name already exists: ") + name;
        }
    }
    for (std::size_t i = 0; i < current->files.size(); ++i) {
        if (current->files[i].name == name) {
            return;
        }
    }

    File file;
    file.name = name;
    current->files.push_back(file);
}

void FileSystem::writeFile(const std::string& name, const std::string& text, bool append) {
    if (!isValidName(name)) {
        throw std::string("Invalid file name: ") + name;
    }

    Directory* current = findDirectory(splitAbsolutePath(currentPath_));
    if (current == 0) {
        throw std::string("Current directory is unavailable.");
    }

    for (std::size_t i = 0; i < current->directories.size(); ++i) {
        if (current->directories[i].name == name) {
            throw std::string("A directory cannot be used as a file: ") + name;
        }
    }

    File* file = 0;
    for (std::size_t i = 0; i < current->files.size(); ++i) {
        if (current->files[i].name == name) {
            file = &current->files[i];
            break;
        }
    }

    if (file == 0) {
        File newFile;
        newFile.name = name;
        current->files.push_back(newFile);
        file = &current->files.back();
    }

    if (!append) {
        file->lines.clear();
        if (!text.empty()) {
            file->lines.push_back(text);
        }
    } else {
        file->lines.push_back(text);
    }
}

std::vector<std::string> FileSystem::readFile(const std::string& name) const {
    if (!isValidName(name)) {
        throw std::string("Invalid file name: ") + name;
    }
    const std::string absolutePath = joinPath(currentPath_, name);
    const File* file = findFile(absolutePath);
    if (file == 0) {
        throw std::string("File does not exist: ") + name;
    }
    return file->lines;
}

void FileSystem::removeFile(const std::string& name) {
    if (!isValidName(name)) {
        throw std::string("Invalid file name: ") + name;
    }

    Directory* current = findDirectory(splitAbsolutePath(currentPath_));
    if (current == 0) {
        throw std::string("Current directory is unavailable.");
    }

    for (std::size_t i = 0; i < current->directories.size(); ++i) {
        if (current->directories[i].name == name) {
            throw std::string("Cannot remove a directory with rm: ") + name;
        }
    }
    for (std::size_t i = 0; i < current->files.size(); ++i) {
        if (current->files[i].name == name) {
            current->files.erase(current->files.begin() + static_cast<long>(i));
            return;
        }
    }
    throw std::string("File does not exist: ") + name;
}

std::vector<std::string> FileSystem::listCurrentDirectory() const {
    const Directory* current = findDirectory(splitAbsolutePath(currentPath_));
    if (current == 0) {
        throw std::string("Current directory is unavailable.");
    }

    std::vector<std::string> names;
    for (std::size_t i = 0; i < current->files.size(); ++i) {
        names.push_back(current->files[i].name);
    }
    for (std::size_t i = 0; i < current->directories.size(); ++i) {
        names.push_back(current->directories[i].name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool FileSystem::fileExistsAbsolute(const std::string& absolutePath) const {
    return findFile(absolutePath) != 0;
}

bool FileSystem::directoryExistsAbsolute(const std::string& absolutePath) const {
    return findDirectory(splitAbsolutePath(absolutePath)) != 0;
}

bool FileSystem::readFileAbsolute(const std::string& absolutePath,
                                  std::vector<std::string>& lines) const {
    const File* file = findFile(absolutePath);
    if (file == 0) {
        return false;
    }
    lines = file->lines;
    return true;
}

void FileSystem::writeFileAbsolute(const std::string& absolutePath,
                                  const std::vector<std::string>& lines) {
    if (absolutePath.empty() || absolutePath[0] != '/') {
        throw std::string("An absolute file path is required.");
    }
    const std::vector<std::string> parts = splitAbsolutePath(absolutePath);
    if (parts.empty() || !isValidName(parts.back())) {
        throw std::string("Invalid absolute file path: ") + absolutePath;
    }

    std::vector<std::string> parentParts(parts.begin(), parts.end() - 1);
    Directory* parent = &root_;
    for (std::size_t i = 0; i < parentParts.size(); ++i) {
        for (std::size_t f = 0; f < parent->files.size(); ++f) {
            if (parent->files[f].name == parentParts[i]) {
                throw std::string("A file blocks directory path: ") + absolutePath;
            }
        }
        Directory* next = 0;
        for (std::size_t d = 0; d < parent->directories.size(); ++d) {
            if (parent->directories[d].name == parentParts[i]) {
                next = &parent->directories[d];
                break;
            }
        }
        if (next == 0) {
            Directory newDirectory;
            newDirectory.name = parentParts[i];
            parent->directories.push_back(newDirectory);
            next = &parent->directories.back();
        }
        parent = next;
    }

    const std::string fileName = parts.back();
    for (std::size_t d = 0; d < parent->directories.size(); ++d) {
        if (parent->directories[d].name == fileName) {
            throw std::string("A directory blocks file path: ") + absolutePath;
        }
    }
    for (std::size_t f = 0; f < parent->files.size(); ++f) {
        if (parent->files[f].name == fileName) {
            parent->files[f].lines = lines;
            return;
        }
    }

    File file;
    file.name = fileName;
    file.lines = lines;
    parent->files.push_back(file);
}

bool FileSystem::removeFileAbsolute(const std::string& absolutePath) {
    const std::vector<std::string> parts = splitAbsolutePath(absolutePath);
    if (parts.empty()) {
        return false;
    }
    std::vector<std::string> parentParts(parts.begin(), parts.end() - 1);
    Directory* parent = findDirectory(parentParts);
    if (parent == 0) {
        return false;
    }
    for (std::size_t i = 0; i < parent->files.size(); ++i) {
        if (parent->files[i].name == parts.back()) {
            parent->files.erase(parent->files.begin() + static_cast<long>(i));
            return true;
        }
    }
    return false;
}

void FileSystem::collectRecursively(const Directory& directory,
                                    const std::string& prefix,
                                    std::vector<FileSnapshot>& result) {
    for (std::size_t i = 0; i < directory.files.size(); ++i) {
        FileSnapshot entry;
        entry.path = prefix.empty() ? directory.files[i].name
                                    : prefix + "/" + directory.files[i].name;
        entry.lines = directory.files[i].lines;
        result.push_back(entry);
    }

    for (std::size_t i = 0; i < directory.directories.size(); ++i) {
        const std::string nextPrefix = prefix.empty()
                                           ? directory.directories[i].name
                                           : prefix + "/" + directory.directories[i].name;
        collectRecursively(directory.directories[i], nextPrefix, result);
    }
}

std::vector<FileSnapshot> FileSystem::collectFiles(const std::string& absoluteDirectory) const {
    const Directory* directory = findDirectory(splitAbsolutePath(absoluteDirectory));
    if (directory == 0) {
        throw std::string("Directory does not exist: ") + absoluteDirectory;
    }

    std::vector<FileSnapshot> result;
    collectRecursively(*directory, "", result);
    std::sort(result.begin(), result.end(),
              [](const FileSnapshot& left, const FileSnapshot& right) {
                  return left.path < right.path;
              });
    return result;
}

std::string FileSystem::joinPath(const std::string& directory, const std::string& name) {
    if (directory == "/") {
        return "/" + name;
    }
    return directory + "/" + name;
}

bool FileSystem::isPathWithin(const std::string& path, const std::string& root) {
    if (root == "/") {
        return !path.empty() && path[0] == '/';
    }
    if (path == root) {
        return true;
    }
    return path.size() > root.size() &&
           path.compare(0, root.size(), root) == 0 &&
           path[root.size()] == '/';
}

std::string FileSystem::relativePath(const std::string& path, const std::string& root) {
    if (!isPathWithin(path, root)) {
        throw std::string("Path is outside the repository root.");
    }
    if (path == root) {
        return "";
    }
    if (root == "/") {
        return path.substr(1);
    }
    return path.substr(root.size() + 1);
}

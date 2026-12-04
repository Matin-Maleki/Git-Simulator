#ifndef FILE_SYSTEM_H
#define FILE_SYSTEM_H

#include <string>
#include <vector>

struct FileSnapshot {
    std::string path;
    std::vector<std::string> lines;
};

struct File {
    std::string name;
    std::vector<std::string> lines;
};

struct Directory {
    std::string name;
    std::vector<File> files;
    std::vector<Directory> directories;
};

class FileSystem {
public:
    FileSystem();

    const std::string& currentPath() const;
    std::string resolvePath(const std::string& path) const;

    void changeDirectory(const std::string& path);
    void makeDirectory(const std::string& name);
    void touchFile(const std::string& name);
    void writeFile(const std::string& name, const std::string& text, bool append);
    std::vector<std::string> readFile(const std::string& name) const;
    void removeFile(const std::string& name);
    std::vector<std::string> listCurrentDirectory() const;

    bool fileExistsAbsolute(const std::string& absolutePath) const;
    bool directoryExistsAbsolute(const std::string& absolutePath) const;
    bool readFileAbsolute(const std::string& absolutePath,
                          std::vector<std::string>& lines) const;
    void writeFileAbsolute(const std::string& absolutePath,
                           const std::vector<std::string>& lines);
    bool removeFileAbsolute(const std::string& absolutePath);
    std::vector<FileSnapshot> collectFiles(const std::string& absoluteDirectory) const;

    static bool isValidName(const std::string& name);
    static std::string joinPath(const std::string& directory,
                                const std::string& name);
    static bool isPathWithin(const std::string& path, const std::string& root);
    static std::string relativePath(const std::string& path,
                                    const std::string& root);

private:
    Directory root_;
    std::string currentPath_;

    static std::vector<std::string> splitAbsolutePath(const std::string& path);
    static std::string buildAbsolutePath(const std::vector<std::string>& parts);

    Directory* findDirectory(const std::vector<std::string>& parts);
    const Directory* findDirectory(const std::vector<std::string>& parts) const;
    File* findFile(const std::string& absolutePath);
    const File* findFile(const std::string& absolutePath) const;

    static void collectRecursively(const Directory& directory,
                                   const std::string& prefix,
                                   std::vector<FileSnapshot>& result);
};

#endif

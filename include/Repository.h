#ifndef REPOSITORY_H
#define REPOSITORY_H

#include "FileSystem.h"

#include <string>
#include <vector>

struct Commit {
    int id;
    int parentId;
    std::string message;
    std::string authorName;
    std::string authorEmail;
    std::string date;
    std::vector<FileSnapshot> snapshot;
};

class Repository {
public:
    explicit Repository(const std::string& rootPath);

    const std::string& rootPath() const;
    const std::string& branchName() const;
    int headId() const;

    std::vector<FileSnapshot>& staging();
    const std::vector<FileSnapshot>& staging() const;
    const std::vector<Commit>& commits() const;

    const Commit* findCommit(int id) const;
    const Commit* headCommit() const;
    int createCommit(const std::string& message,
                     const std::string& authorName,
                     const std::string& authorEmail,
                     const std::string& date);

private:
    std::string rootPath_;
    std::string branchName_;
    int headId_;
    int nextCommitId_;
    std::vector<FileSnapshot> staging_;
    std::vector<Commit> commits_;
};

#endif

#ifndef REPOSITORY_H
#define REPOSITORY_H

#include "FileSystem.h"

#include <string>
#include <vector>

struct Commit {
    int id;
    int parentId;
    int secondParentId;
    std::string message;
    std::string authorName;
    std::string authorEmail;
    std::string date;
    std::vector<FileSnapshot> snapshot;
};

struct Branch {
    std::string name;
    int commitId;
};

class Repository {
public:
    explicit Repository(const std::string& rootPath);

    const std::string& rootPath() const;
    const std::string& branchName() const;
    bool isDetached() const;
    int headId() const;

    std::vector<FileSnapshot>& staging();
    const std::vector<FileSnapshot>& staging() const;
    const std::vector<Commit>& commits() const;

    const Commit* findCommit(int id) const;
    const Commit* headCommit() const;
    int createCommit(const std::string& message,
                     const std::string& authorName,
                     const std::string& authorEmail,
                     const std::string& date,
                     int secondParentId = 0);

    bool hasBranch(const std::string& name) const;
    const Branch* findBranch(const std::string& name) const;
    std::vector<Branch> sortedBranches() const;
    void createBranch(const std::string& name);
    void deleteBranch(const std::string& name);
    void checkoutBranch(const std::string& name);
    void checkoutDetached(int commitId);
    void setBranchHead(const std::string& name, int commitId);

    bool isAncestor(int ancestorId, int descendantId) const;
    int findMergeBase(int firstId, int secondId) const;
    std::vector<const Commit*> historyFromHead() const;

    bool mergeInProgress() const;
    const std::string& mergeBranchName() const;
    int mergeParentId() const;
    const std::vector<std::string>& unresolvedPaths() const;
    void beginMerge(const std::string& branchName,
                    int secondParentId,
                    const std::vector<std::string>& unresolved);
    void resolveConflict(const std::string& path);
    void finishMerge();

private:
    std::string rootPath_;
    std::string currentBranch_;
    int detachedHeadId_;
    int nextCommitId_;
    std::vector<Branch> branches_;
    std::vector<FileSnapshot> staging_;
    std::vector<Commit> commits_;

    bool mergeInProgress_;
    std::string mergeBranchName_;
    int mergeParentId_;
    std::vector<std::string> unresolvedPaths_;

    int branchCommitId(const std::string& name) const;
};

#endif

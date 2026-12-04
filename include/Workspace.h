#ifndef WORKSPACE_H
#define WORKSPACE_H

#include "FileSystem.h"
#include "Repository.h"

#include <string>
#include <vector>

struct StatusItem {
    std::string path;
    std::string state;
};

struct RepositoryStatus {
    std::vector<StatusItem> staged;
    std::vector<StatusItem> modifiedNotStaged;
    std::vector<StatusItem> untracked;

    bool isClean() const;
    bool hasUncommittedTrackedChanges() const;
};

enum MergeKind {
    MERGE_ALREADY_UP_TO_DATE,
    MERGE_FAST_FORWARD,
    MERGE_AUTO_COMMITTED,
    MERGE_CONFLICTS
};

struct MergeResult {
    MergeKind kind;
    int commitId;
    std::vector<std::string> messages;
};

class Workspace {
public:
    Workspace();

    FileSystem& fileSystem();
    const FileSystem& fileSystem() const;

    void configureUserName(const std::string& name);
    void configureUserEmail(const std::string& email);
    const std::string& userName() const;
    const std::string& userEmail() const;

    void initializeRepository();
    Repository& requireRepository();
    const Repository& requireRepository() const;

    void addFile(const std::string& fileName);
    void addCurrentDirectory();
    void resetFile(const std::string& fileName);
    bool commit(const std::string& message, const std::string& date, int& newId);
    RepositoryStatus status() const;

    std::vector<Branch> listBranches() const;
    void createBranch(const std::string& name);
    void deleteBranch(const std::string& name);
    bool checkoutBranch(const std::string& name);
    void checkoutCommit(int commitId);
    void diffFile(const std::string& fileName,
                  std::vector<std::string>& output) const;
    MergeResult mergeBranch(const std::string& branchName,
                            const std::string& date);

private:
    FileSystem fileSystem_;
    std::vector<Repository> repositories_;
    std::string userName_;
    std::string userEmail_;

    Repository* findRepositoryForCurrentDirectory();
    const Repository* findRepositoryForCurrentDirectory() const;

    static const FileSnapshot* findSnapshot(const std::vector<FileSnapshot>& files,
                                            const std::string& path);
    static FileSnapshot* findSnapshot(std::vector<FileSnapshot>& files,
                                      const std::string& path);
    static bool sameSnapshot(const std::vector<FileSnapshot>& left,
                             const std::vector<FileSnapshot>& right);
    static bool sameFile(const FileSnapshot* left, const FileSnapshot* right);
    static void sortSnapshots(std::vector<FileSnapshot>& files);
    static void upsertSnapshot(std::vector<FileSnapshot>& files,
                               const FileSnapshot& entry);
    static void eraseSnapshot(std::vector<FileSnapshot>& files,
                              const std::string& path);
    static bool relativePathWithin(const std::string& path,
                                   const std::string& directoryPrefix);
    static void sortStatusItems(std::vector<StatusItem>& items);

    void requireCleanTrackedWorktree(const Repository& repository) const;
    void checkUntrackedCollisions(const Repository& repository,
                                  const std::vector<FileSnapshot>& destination) const;
    void applySnapshot(const Repository& repository,
                       const std::vector<FileSnapshot>& destination);
    static FileSnapshot mergeFileLines(const FileSnapshot* base,
                                       const FileSnapshot* ours,
                                       const FileSnapshot* theirs,
                                       const std::string& branchName,
                                       bool& conflict);
};

#endif

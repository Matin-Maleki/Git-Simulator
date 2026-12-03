#include "Repository.h"

#include <string>
#include <vector>

Repository::Repository(const std::string& rootPath)
    : rootPath_(rootPath), branchName_("main"), headId_(0), nextCommitId_(1) {
}

const std::string& Repository::rootPath() const {
    return rootPath_;
}

const std::string& Repository::branchName() const {
    return branchName_;
}

int Repository::headId() const {
    return headId_;
}

std::vector<FileSnapshot>& Repository::staging() {
    return staging_;
}

const std::vector<FileSnapshot>& Repository::staging() const {
    return staging_;
}

const std::vector<Commit>& Repository::commits() const {
    return commits_;
}

const Commit* Repository::findCommit(int id) const {
    for (std::size_t i = 0; i < commits_.size(); ++i) {
        if (commits_[i].id == id) {
            return &commits_[i];
        }
    }
    return 0;
}

const Commit* Repository::headCommit() const {
    if (headId_ == 0) {
        return 0;
    }
    return findCommit(headId_);
}

int Repository::createCommit(const std::string& message,
                             const std::string& authorName,
                             const std::string& authorEmail,
                             const std::string& date) {
    Commit commit;
    commit.id = nextCommitId_;
    commit.parentId = headId_;
    commit.message = message;
    commit.authorName = authorName;
    commit.authorEmail = authorEmail;
    commit.date = date;
    commit.snapshot = staging_;

    commits_.push_back(commit);
    headId_ = nextCommitId_;
    ++nextCommitId_;
    return headId_;
}

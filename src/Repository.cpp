#include "Repository.h"

#include <algorithm>
#include <string>
#include <vector>

Repository::Repository(const std::string& rootPath)
    : rootPath_(rootPath), currentBranch_("main"), detachedHeadId_(0),
      nextCommitId_(1), mergeInProgress_(false), mergeParentId_(0) {
    Branch mainBranch;
    mainBranch.name = "main";
    mainBranch.commitId = 0;
    branches_.push_back(mainBranch);
}

const std::string& Repository::rootPath() const { return rootPath_; }
const std::string& Repository::branchName() const { return currentBranch_; }
bool Repository::isDetached() const { return currentBranch_.empty(); }

int Repository::branchCommitId(const std::string& name) const {
    for (std::size_t i = 0; i < branches_.size(); ++i) {
        if (branches_[i].name == name) return branches_[i].commitId;
    }
    return 0;
}

int Repository::headId() const {
    return isDetached() ? detachedHeadId_ : branchCommitId(currentBranch_);
}

std::vector<FileSnapshot>& Repository::staging() { return staging_; }
const std::vector<FileSnapshot>& Repository::staging() const { return staging_; }
const std::vector<Commit>& Repository::commits() const { return commits_; }

const Commit* Repository::findCommit(int id) const {
    if (id == 0) return 0;
    for (std::size_t i = 0; i < commits_.size(); ++i) {
        if (commits_[i].id == id) return &commits_[i];
    }
    return 0;
}

const Commit* Repository::headCommit() const { return findCommit(headId()); }

int Repository::createCommit(const std::string& message,
                             const std::string& authorName,
                             const std::string& authorEmail,
                             const std::string& date,
                             int secondParentId) {
    Commit commit;
    commit.id = nextCommitId_;
    commit.parentId = headId();
    commit.secondParentId = secondParentId;
    commit.message = message;
    commit.authorName = authorName;
    commit.authorEmail = authorEmail;
    commit.date = date;
    commit.snapshot = staging_;
    commits_.push_back(commit);

    if (isDetached()) {
        detachedHeadId_ = nextCommitId_;
    } else {
        setBranchHead(currentBranch_, nextCommitId_);
    }
    ++nextCommitId_;
    return commit.id;
}

bool Repository::hasBranch(const std::string& name) const {
    return findBranch(name) != 0;
}

const Branch* Repository::findBranch(const std::string& name) const {
    for (std::size_t i = 0; i < branches_.size(); ++i) {
        if (branches_[i].name == name) return &branches_[i];
    }
    return 0;
}

std::vector<Branch> Repository::sortedBranches() const {
    std::vector<Branch> result = branches_;
    std::sort(result.begin(), result.end(),
              [](const Branch& left, const Branch& right) {
                  return left.name < right.name;
              });
    return result;
}

void Repository::createBranch(const std::string& name) {
    if (hasBranch(name)) throw std::string("A branch named '") + name + "' already exists.";
    Branch branch;
    branch.name = name;
    branch.commitId = headId();
    branches_.push_back(branch);
}

void Repository::deleteBranch(const std::string& name) {
    if (!hasBranch(name)) throw std::string("Branch does not exist: ") + name;
    if (!isDetached() && currentBranch_ == name) {
        throw std::string("Cannot delete the currently checked out branch: ") + name;
    }
    for (std::size_t i = 0; i < branches_.size(); ++i) {
        if (branches_[i].name == name) {
            branches_.erase(branches_.begin() + static_cast<long>(i));
            return;
        }
    }
}

void Repository::checkoutBranch(const std::string& name) {
    if (!hasBranch(name)) throw std::string("Branch does not exist: ") + name;
    currentBranch_ = name;
    detachedHeadId_ = 0;
}

void Repository::checkoutDetached(int commitId) {
    if (findCommit(commitId) == 0) {
        throw std::string("Commit does not exist: ") + std::to_string(commitId);
    }
    currentBranch_.clear();
    detachedHeadId_ = commitId;
}

void Repository::setBranchHead(const std::string& name, int commitId) {
    for (std::size_t i = 0; i < branches_.size(); ++i) {
        if (branches_[i].name == name) {
            branches_[i].commitId = commitId;
            return;
        }
    }
    throw std::string("Branch does not exist: ") + name;
}

bool Repository::isAncestor(int ancestorId, int descendantId) const {
    if (ancestorId == 0) return true;
    if (descendantId == 0) return false;
    std::vector<int> pending;
    std::vector<int> visited;
    pending.push_back(descendantId);
    while (!pending.empty()) {
        const int current = pending.back();
        pending.pop_back();
        if (current == ancestorId) return true;
        bool seen = false;
        for (std::size_t i = 0; i < visited.size(); ++i) {
            if (visited[i] == current) { seen = true; break; }
        }
        if (seen) continue;
        visited.push_back(current);
        const Commit* commit = findCommit(current);
        if (commit != 0) {
            if (commit->parentId != 0) pending.push_back(commit->parentId);
            if (commit->secondParentId != 0) pending.push_back(commit->secondParentId);
        }
    }
    return false;
}

int Repository::findMergeBase(int firstId, int secondId) const {
    if (firstId == 0 || secondId == 0) return 0;

    std::vector<int> firstAncestors;
    std::vector<int> firstPending;
    std::size_t firstIndex = 0;
    firstPending.push_back(firstId);
    while (firstIndex < firstPending.size()) {
        const int current = firstPending[firstIndex++];
        bool seen = false;
        for (std::size_t i = 0; i < firstAncestors.size(); ++i) {
            if (firstAncestors[i] == current) { seen = true; break; }
        }
        if (seen) continue;
        firstAncestors.push_back(current);
        const Commit* commit = findCommit(current);
        if (commit != 0) {
            if (commit->parentId != 0) firstPending.push_back(commit->parentId);
            if (commit->secondParentId != 0) firstPending.push_back(commit->secondParentId);
        }
    }

    std::vector<int> secondAncestors;
    std::vector<int> secondPending;
    std::size_t secondIndex = 0;
    secondPending.push_back(secondId);
    while (secondIndex < secondPending.size()) {
        const int current = secondPending[secondIndex++];
        bool seen = false;
        for (std::size_t i = 0; i < secondAncestors.size(); ++i) {
            if (secondAncestors[i] == current) { seen = true; break; }
        }
        if (seen) continue;
        secondAncestors.push_back(current);
        const Commit* commit = findCommit(current);
        if (commit != 0) {
            if (commit->parentId != 0) secondPending.push_back(commit->parentId);
            if (commit->secondParentId != 0) secondPending.push_back(commit->secondParentId);
        }
    }

    std::vector<int> commonAncestors;
    for (std::size_t i = 0; i < secondAncestors.size(); ++i) {
        for (std::size_t j = 0; j < firstAncestors.size(); ++j) {
            if (secondAncestors[i] == firstAncestors[j]) {
                commonAncestors.push_back(secondAncestors[i]);
                break;
            }
        }
    }

    // A best merge base is a common ancestor that is not an ancestor of
    // another common ancestor. In criss-cross histories, choose the largest
    // commit ID deterministically if more than one best base exists.
    int bestId = 0;
    for (std::size_t i = 0; i < commonAncestors.size(); ++i) {
        bool olderThanAnotherCommon = false;
        for (std::size_t j = 0; j < commonAncestors.size(); ++j) {
            if (i != j && isAncestor(commonAncestors[i], commonAncestors[j])) {
                olderThanAnotherCommon = true;
                break;
            }
        }
        if (!olderThanAnotherCommon && commonAncestors[i] > bestId) {
            bestId = commonAncestors[i];
        }
    }
    return bestId;
}

std::vector<const Commit*> Repository::historyFromHead() const {
    std::vector<const Commit*> result;
    std::vector<int> pending;
    std::vector<int> visited;
    if (headId() != 0) pending.push_back(headId());
    while (!pending.empty()) {
        const int current = pending.back();
        pending.pop_back();
        bool seen = false;
        for (std::size_t i = 0; i < visited.size(); ++i) {
            if (visited[i] == current) { seen = true; break; }
        }
        if (seen) continue;
        visited.push_back(current);
        const Commit* commit = findCommit(current);
        if (commit != 0) {
            result.push_back(commit);
            if (commit->parentId != 0) pending.push_back(commit->parentId);
            if (commit->secondParentId != 0) pending.push_back(commit->secondParentId);
        }
    }
    std::sort(result.begin(), result.end(),
              [](const Commit* left, const Commit* right) {
                  return left->id > right->id;
              });
    return result;
}

bool Repository::mergeInProgress() const { return mergeInProgress_; }
const std::string& Repository::mergeBranchName() const { return mergeBranchName_; }
int Repository::mergeParentId() const { return mergeParentId_; }
const std::vector<std::string>& Repository::unresolvedPaths() const { return unresolvedPaths_; }

void Repository::beginMerge(const std::string& branchName,
                            int secondParentId,
                            const std::vector<std::string>& unresolved) {
    mergeInProgress_ = true;
    mergeBranchName_ = branchName;
    mergeParentId_ = secondParentId;
    unresolvedPaths_ = unresolved;
}

void Repository::resolveConflict(const std::string& path) {
    for (std::size_t i = 0; i < unresolvedPaths_.size(); ++i) {
        if (unresolvedPaths_[i] == path) {
            unresolvedPaths_.erase(unresolvedPaths_.begin() + static_cast<long>(i));
            return;
        }
    }
}

void Repository::finishMerge() {
    mergeInProgress_ = false;
    mergeBranchName_.clear();
    mergeParentId_ = 0;
    unresolvedPaths_.clear();
}

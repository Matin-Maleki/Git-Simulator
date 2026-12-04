#include "Workspace.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

bool RepositoryStatus::isClean() const {
    return staged.empty() && modifiedNotStaged.empty() && untracked.empty();
}

bool RepositoryStatus::hasUncommittedTrackedChanges() const {
    return !staged.empty() || !modifiedNotStaged.empty();
}

Workspace::Workspace() : userName_(""), userEmail_("") {
}

FileSystem& Workspace::fileSystem() { return fileSystem_; }
const FileSystem& Workspace::fileSystem() const { return fileSystem_; }

void Workspace::configureUserName(const std::string& name) {
    if (name.empty()) throw std::string("User name cannot be empty.");
    userName_ = name;
}

void Workspace::configureUserEmail(const std::string& email) {
    if (email.empty()) throw std::string("User email cannot be empty.");
    userEmail_ = email;
}

const std::string& Workspace::userName() const { return userName_; }
const std::string& Workspace::userEmail() const { return userEmail_; }

void Workspace::initializeRepository() {
    const std::string current = fileSystem_.currentPath();
    for (std::size_t i = 0; i < repositories_.size(); ++i) {
        const std::string existing = repositories_[i].rootPath();
        if (FileSystem::isPathWithin(current, existing) ||
            FileSystem::isPathWithin(existing, current)) {
            throw std::string("A repository already exists in this directory tree.");
        }
    }
    repositories_.push_back(Repository(current));
}

Repository* Workspace::findRepositoryForCurrentDirectory() {
    const std::string current = fileSystem_.currentPath();
    Repository* best = 0;
    std::size_t bestLength = 0;
    for (std::size_t i = 0; i < repositories_.size(); ++i) {
        const std::string root = repositories_[i].rootPath();
        if (FileSystem::isPathWithin(current, root) && root.size() >= bestLength) {
            best = &repositories_[i];
            bestLength = root.size();
        }
    }
    return best;
}

const Repository* Workspace::findRepositoryForCurrentDirectory() const {
    const std::string current = fileSystem_.currentPath();
    const Repository* best = 0;
    std::size_t bestLength = 0;
    for (std::size_t i = 0; i < repositories_.size(); ++i) {
        const std::string root = repositories_[i].rootPath();
        if (FileSystem::isPathWithin(current, root) && root.size() >= bestLength) {
            best = &repositories_[i];
            bestLength = root.size();
        }
    }
    return best;
}

Repository& Workspace::requireRepository() {
    Repository* repository = findRepositoryForCurrentDirectory();
    if (repository == 0) {
        throw std::string("Not inside a Git repository. Run 'git init' first.");
    }
    return *repository;
}

const Repository& Workspace::requireRepository() const {
    const Repository* repository = findRepositoryForCurrentDirectory();
    if (repository == 0) {
        throw std::string("Not inside a Git repository. Run 'git init' first.");
    }
    return *repository;
}

const FileSnapshot* Workspace::findSnapshot(const std::vector<FileSnapshot>& files,
                                             const std::string& path) {
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (files[i].path == path) return &files[i];
    }
    return 0;
}

FileSnapshot* Workspace::findSnapshot(std::vector<FileSnapshot>& files,
                                       const std::string& path) {
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (files[i].path == path) return &files[i];
    }
    return 0;
}

bool Workspace::sameFile(const FileSnapshot* left, const FileSnapshot* right) {
    if (left == 0 || right == 0) return left == right;
    return left->lines == right->lines;
}

bool Workspace::sameSnapshot(const std::vector<FileSnapshot>& left,
                              const std::vector<FileSnapshot>& right) {
    if (left.size() != right.size()) return false;
    for (std::size_t i = 0; i < left.size(); ++i) {
        if (!sameFile(&left[i], findSnapshot(right, left[i].path))) return false;
    }
    return true;
}

void Workspace::sortSnapshots(std::vector<FileSnapshot>& files) {
    std::sort(files.begin(), files.end(),
              [](const FileSnapshot& left, const FileSnapshot& right) {
                  return left.path < right.path;
              });
}

void Workspace::upsertSnapshot(std::vector<FileSnapshot>& files,
                               const FileSnapshot& entry) {
    FileSnapshot* existing = findSnapshot(files, entry.path);
    if (existing != 0) existing->lines = entry.lines;
    else files.push_back(entry);
    sortSnapshots(files);
}

void Workspace::eraseSnapshot(std::vector<FileSnapshot>& files,
                              const std::string& path) {
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (files[i].path == path) {
            files.erase(files.begin() + static_cast<long>(i));
            return;
        }
    }
}

bool Workspace::relativePathWithin(const std::string& path,
                                   const std::string& directoryPrefix) {
    if (directoryPrefix.empty()) return true;
    if (path == directoryPrefix) return true;
    return path.size() > directoryPrefix.size() &&
           path.compare(0, directoryPrefix.size(), directoryPrefix) == 0 &&
           path[directoryPrefix.size()] == '/';
}

void Workspace::addFile(const std::string& fileName) {
    if (!FileSystem::isValidName(fileName)) {
        throw std::string("git add expects a file name in the current directory.");
    }
    Repository& repository = requireRepository();
    const std::string absolutePath = FileSystem::joinPath(fileSystem_.currentPath(), fileName);
    const std::string relative = FileSystem::relativePath(absolutePath, repository.rootPath());
    std::vector<std::string> lines;
    if (fileSystem_.readFileAbsolute(absolutePath, lines)) {
        FileSnapshot entry;
        entry.path = relative;
        entry.lines = lines;
        upsertSnapshot(repository.staging(), entry);
        repository.resolveConflict(relative);
        return;
    }

    const Commit* head = repository.headCommit();
    const bool wasInStage = findSnapshot(repository.staging(), relative) != 0;
    const bool wasInHead = head != 0 && findSnapshot(head->snapshot, relative) != 0;
    if (!wasInStage && !wasInHead) {
        throw std::string("File is neither present in the working directory nor tracked: ") + fileName;
    }
    eraseSnapshot(repository.staging(), relative);
    repository.resolveConflict(relative);
}

void Workspace::addCurrentDirectory() {
    Repository& repository = requireRepository();
    const std::string current = fileSystem_.currentPath();
    const std::string prefix = FileSystem::relativePath(current, repository.rootPath());
    const std::vector<FileSnapshot> localFiles = fileSystem_.collectFiles(current);
    std::vector<std::string> presentPaths;

    for (std::size_t i = 0; i < localFiles.size(); ++i) {
        FileSnapshot entry;
        entry.path = prefix.empty() ? localFiles[i].path
                                    : prefix + "/" + localFiles[i].path;
        entry.lines = localFiles[i].lines;
        presentPaths.push_back(entry.path);
        upsertSnapshot(repository.staging(), entry);
    }

    std::size_t index = 0;
    while (index < repository.staging().size()) {
        const std::string stagedPath = repository.staging()[index].path;
        if (relativePathWithin(stagedPath, prefix)) {
            bool present = false;
            for (std::size_t j = 0; j < presentPaths.size(); ++j) {
                if (presentPaths[j] == stagedPath) { present = true; break; }
            }
            if (!present) {
                repository.staging().erase(repository.staging().begin() +
                                           static_cast<long>(index));
                continue;
            }
        }
        ++index;
    }
    sortSnapshots(repository.staging());

    std::vector<std::string> conflicts = repository.unresolvedPaths();
    for (std::size_t i = 0; i < conflicts.size(); ++i) {
        if (relativePathWithin(conflicts[i], prefix)) repository.resolveConflict(conflicts[i]);
    }
}

void Workspace::resetFile(const std::string& fileName) {
    if (!FileSystem::isValidName(fileName)) {
        throw std::string("git reset expects a file name in the current directory.");
    }
    Repository& repository = requireRepository();
    const std::string absolutePath = FileSystem::joinPath(fileSystem_.currentPath(), fileName);
    const std::string relative = FileSystem::relativePath(absolutePath, repository.rootPath());
    const Commit* head = repository.headCommit();
    const FileSnapshot* headEntry = head == 0 ? 0 : findSnapshot(head->snapshot, relative);
    if (headEntry == 0) eraseSnapshot(repository.staging(), relative);
    else upsertSnapshot(repository.staging(), *headEntry);
}

bool Workspace::commit(const std::string& message, const std::string& date, int& newId) {
    if (userName_.empty() || userEmail_.empty()) {
        throw std::string("Please configure both user.name and user.email before committing.");
    }
    if (message.empty()) throw std::string("Commit message cannot be empty.");

    Repository& repository = requireRepository();
    if (repository.isDetached()) {
        throw std::string("Cannot commit while HEAD is detached.");
    }
    if (repository.mergeInProgress() && !repository.unresolvedPaths().empty()) {
        std::string remaining;
        for (std::size_t i = 0; i < repository.unresolvedPaths().size(); ++i) {
            if (i != 0) remaining += ", ";
            remaining += repository.unresolvedPaths()[i];
        }
        throw std::string("Cannot commit while merge conflicts remain: ") + remaining;
    }

    const Commit* head = repository.headCommit();
    const std::vector<FileSnapshot> emptySnapshot;
    const std::vector<FileSnapshot>& headSnapshot = head == 0 ? emptySnapshot : head->snapshot;
    if (!repository.mergeInProgress() && sameSnapshot(repository.staging(), headSnapshot)) {
        newId = 0;
        return false;
    }

    const int secondParent = repository.mergeInProgress() ? repository.mergeParentId() : 0;
    newId = repository.createCommit(message, userName_, userEmail_, date, secondParent);
    if (repository.mergeInProgress()) repository.finishMerge();
    return true;
}

void Workspace::sortStatusItems(std::vector<StatusItem>& items) {
    std::sort(items.begin(), items.end(),
              [](const StatusItem& left, const StatusItem& right) {
                  return left.path < right.path;
              });
}

RepositoryStatus Workspace::status() const {
    const Repository& repository = requireRepository();
    RepositoryStatus result;
    const Commit* head = repository.headCommit();
    const std::vector<FileSnapshot> emptySnapshot;
    const std::vector<FileSnapshot>& headSnapshot = head == 0 ? emptySnapshot : head->snapshot;
    const std::vector<FileSnapshot>& stagedSnapshot = repository.staging();
    const std::vector<FileSnapshot> workingFiles = fileSystem_.collectFiles(repository.rootPath());

    for (std::size_t i = 0; i < headSnapshot.size(); ++i) {
        const FileSnapshot* stagedEntry = findSnapshot(stagedSnapshot, headSnapshot[i].path);
        if (stagedEntry == 0 || stagedEntry->lines != headSnapshot[i].lines) {
            StatusItem item;
            item.path = headSnapshot[i].path;
            item.state = stagedEntry == 0 ? "deleted" : "modified";
            result.staged.push_back(item);
        }
    }
    for (std::size_t i = 0; i < stagedSnapshot.size(); ++i) {
        if (findSnapshot(headSnapshot, stagedSnapshot[i].path) == 0) {
            StatusItem item;
            item.path = stagedSnapshot[i].path;
            item.state = "new file";
            result.staged.push_back(item);
        }
    }

    for (std::size_t i = 0; i < stagedSnapshot.size(); ++i) {
        const std::string absolutePath = FileSystem::joinPath(repository.rootPath(),
                                                              stagedSnapshot[i].path);
        std::vector<std::string> liveLines;
        StatusItem item;
        item.path = stagedSnapshot[i].path;
        if (!fileSystem_.readFileAbsolute(absolutePath, liveLines)) {
            item.state = "deleted";
            result.modifiedNotStaged.push_back(item);
        } else if (liveLines != stagedSnapshot[i].lines) {
            item.state = "modified";
            result.modifiedNotStaged.push_back(item);
        }
    }

    for (std::size_t i = 0; i < workingFiles.size(); ++i) {
        if (findSnapshot(stagedSnapshot, workingFiles[i].path) == 0) {
            StatusItem item;
            item.path = workingFiles[i].path;
            item.state = "untracked file";
            result.untracked.push_back(item);
        }
    }
    sortStatusItems(result.staged);
    sortStatusItems(result.modifiedNotStaged);
    sortStatusItems(result.untracked);
    return result;
}

std::vector<Branch> Workspace::listBranches() const {
    return requireRepository().sortedBranches();
}

void Workspace::createBranch(const std::string& name) {
    if (!FileSystem::isValidName(name)) throw std::string("Invalid branch name: ") + name;
    bool onlyDigits = true;
    for (std::size_t i = 0; i < name.size(); ++i) {
        if (name[i] < '0' || name[i] > '9') { onlyDigits = false; break; }
    }
    if (onlyDigits) throw std::string("A branch name cannot contain only digits: ") + name;
    Repository& repository = requireRepository();
    if (repository.headId() == 0) throw std::string("Cannot create a branch before the first commit.");
    repository.createBranch(name);
}

void Workspace::deleteBranch(const std::string& name) {
    requireRepository().deleteBranch(name);
}

void Workspace::requireCleanTrackedWorktree(const Repository& repository) const {
    const RepositoryStatus current = status();
    if (current.hasUncommittedTrackedChanges()) {
        throw std::string("You have staged or modified changes. Commit or discard them before switching.");
    }
    (void)repository;
}

void Workspace::checkUntrackedCollisions(const Repository& repository,
                                        const std::vector<FileSnapshot>& destination) const {
    const RepositoryStatus current = status();
    for (std::size_t i = 0; i < current.untracked.size(); ++i) {
        if (findSnapshot(destination, current.untracked[i].path) != 0) {
            throw std::string("Untracked file would be overwritten by checkout: ") +
                  current.untracked[i].path;
        }
    }
    (void)repository;
}

void Workspace::applySnapshot(const Repository& repository,
                              const std::vector<FileSnapshot>& destination) {
    const Commit* currentHead = repository.headCommit();
    if (currentHead != 0) {
        for (std::size_t i = 0; i < currentHead->snapshot.size(); ++i) {
            const std::string absolute = FileSystem::joinPath(repository.rootPath(),
                                                              currentHead->snapshot[i].path);
            fileSystem_.removeFileAbsolute(absolute);
        }
    }
    for (std::size_t i = 0; i < destination.size(); ++i) {
        const std::string absolute = FileSystem::joinPath(repository.rootPath(),
                                                          destination[i].path);
        fileSystem_.writeFileAbsolute(absolute, destination[i].lines);
    }
}

bool Workspace::checkoutBranch(const std::string& name) {
    Repository& repository = requireRepository();
    if (repository.mergeInProgress()) {
        throw std::string("Cannot checkout while a merge is in progress.");
    }
    if (!repository.hasBranch(name)) throw std::string("Branch does not exist: ") + name;
    if (!repository.isDetached() && repository.branchName() == name) return true;

    requireCleanTrackedWorktree(repository);
    const Branch* branch = repository.findBranch(name);
    const Commit* destinationCommit = branch->commitId == 0 ? 0 : repository.findCommit(branch->commitId);
    const std::vector<FileSnapshot> emptySnapshot;
    const std::vector<FileSnapshot>& destination = destinationCommit == 0
                                                       ? emptySnapshot
                                                       : destinationCommit->snapshot;
    checkUntrackedCollisions(repository, destination);
    applySnapshot(repository, destination);
    repository.staging() = destination;
    repository.checkoutBranch(name);
    return false;
}

void Workspace::checkoutCommit(int commitId) {
    Repository& repository = requireRepository();
    if (repository.mergeInProgress()) {
        throw std::string("Cannot checkout while a merge is in progress.");
    }
    const Commit* destinationCommit = repository.findCommit(commitId);
    if (destinationCommit == 0) throw std::string("Commit does not exist: ") + std::to_string(commitId);
    requireCleanTrackedWorktree(repository);
    checkUntrackedCollisions(repository, destinationCommit->snapshot);
    applySnapshot(repository, destinationCommit->snapshot);
    repository.staging() = destinationCommit->snapshot;
    repository.checkoutDetached(commitId);
}

void Workspace::diffFile(const std::string& fileName,
                          std::vector<std::string>& output) const {
    if (!FileSystem::isValidName(fileName)) {
        throw std::string("git diff expects a file name in the current directory.");
    }
    const Repository& repository = requireRepository();
    const std::string absolute = FileSystem::joinPath(fileSystem_.currentPath(), fileName);
    const std::string relative = FileSystem::relativePath(absolute, repository.rootPath());
    const FileSnapshot* staged = findSnapshot(repository.staging(), relative);
    if (staged == 0) throw std::string("Cannot diff an untracked or unstaged file: ") + fileName;
    std::vector<std::string> working;
    if (!fileSystem_.readFileAbsolute(absolute, working)) {
        throw std::string("File does not exist: ") + fileName;
    }

    const std::size_t count = staged->lines.size() > working.size()
                                  ? staged->lines.size() : working.size();
    for (std::size_t i = 0; i < count; ++i) {
        const bool hasOld = i < staged->lines.size();
        const bool hasNew = i < working.size();
        if (hasOld && hasNew && staged->lines[i] == working[i]) continue;
        output.push_back("Line " + std::to_string(i + 1) + ":");
        if (hasOld) output.push_back("- " + staged->lines[i]);
        if (hasNew) output.push_back("+ " + working[i]);
    }
}

FileSnapshot Workspace::mergeFileLines(const FileSnapshot* base,
                                       const FileSnapshot* ours,
                                       const FileSnapshot* theirs,
                                       const std::string& branchName,
                                       bool& conflict) {
    FileSnapshot result;
    result.path = ours != 0 ? ours->path : (theirs != 0 ? theirs->path : base->path);
    const std::size_t baseSize = base == 0 ? 0 : base->lines.size();
    const std::size_t oursSize = ours == 0 ? 0 : ours->lines.size();
    const std::size_t theirsSize = theirs == 0 ? 0 : theirs->lines.size();
    std::size_t count = baseSize;
    if (oursSize > count) count = oursSize;
    if (theirsSize > count) count = theirsSize;

    for (std::size_t i = 0; i < count; ++i) {
        const bool hasBase = base != 0 && i < base->lines.size();
        const bool hasOurs = ours != 0 && i < ours->lines.size();
        const bool hasTheirs = theirs != 0 && i < theirs->lines.size();
        const std::string baseLine = hasBase ? base->lines[i] : "";
        const std::string oursLine = hasOurs ? ours->lines[i] : "";
        const std::string theirsLine = hasTheirs ? theirs->lines[i] : "";
        const bool oursEqualsTheirs = hasOurs == hasTheirs &&
                                      (!hasOurs || oursLine == theirsLine);
        const bool oursEqualsBase = hasOurs == hasBase &&
                                    (!hasOurs || oursLine == baseLine);
        const bool theirsEqualsBase = hasTheirs == hasBase &&
                                      (!hasTheirs || theirsLine == baseLine);

        if (oursEqualsTheirs) {
            if (hasOurs) result.lines.push_back(oursLine);
        } else if (oursEqualsBase) {
            if (hasTheirs) result.lines.push_back(theirsLine);
        } else if (theirsEqualsBase) {
            if (hasOurs) result.lines.push_back(oursLine);
        } else {
            conflict = true;
            result.lines.push_back("<<<<<<< HEAD");
            result.lines.push_back(hasOurs ? oursLine : "");
            result.lines.push_back("=======");
            result.lines.push_back(hasTheirs ? theirsLine : "");
            result.lines.push_back(">>>>>>> " + branchName);
        }
    }
    return result;
}

MergeResult Workspace::mergeBranch(const std::string& branchName,
                                   const std::string& date) {
    Repository& repository = requireRepository();
    if (repository.isDetached()) throw std::string("Cannot merge while HEAD is detached.");
    if (repository.mergeInProgress()) throw std::string("A merge is already in progress.");
    if (!repository.hasBranch(branchName)) throw std::string("Branch does not exist: ") + branchName;
    requireCleanTrackedWorktree(repository);

    const Branch* targetBranch = repository.findBranch(branchName);
    const int oursId = repository.headId();
    const int theirsId = targetBranch->commitId;
    MergeResult result;
    result.commitId = 0;
    result.messages.clear();

    if (theirsId == oursId || repository.isAncestor(theirsId, oursId)) {
        result.kind = MERGE_ALREADY_UP_TO_DATE;
        return result;
    }
    if (repository.isAncestor(oursId, theirsId)) {
        const Commit* destinationCommit = repository.findCommit(theirsId);
        if (destinationCommit == 0) throw std::string("Target branch has no commit to merge.");
        checkUntrackedCollisions(repository, destinationCommit->snapshot);
        applySnapshot(repository, destinationCommit->snapshot);
        repository.staging() = destinationCommit->snapshot;
        repository.setBranchHead(repository.branchName(), theirsId);
        result.kind = MERGE_FAST_FORWARD;
        return result;
    }

    const int baseId = repository.findMergeBase(oursId, theirsId);
    const Commit* baseCommit = repository.findCommit(baseId);
    const Commit* oursCommit = repository.findCommit(oursId);
    const Commit* theirsCommit = repository.findCommit(theirsId);
    const std::vector<FileSnapshot> emptySnapshot;
    const std::vector<FileSnapshot>& baseSnapshot = baseCommit == 0 ? emptySnapshot : baseCommit->snapshot;
    const std::vector<FileSnapshot>& oursSnapshot = oursCommit == 0 ? emptySnapshot : oursCommit->snapshot;
    const std::vector<FileSnapshot>& theirsSnapshot = theirsCommit == 0 ? emptySnapshot : theirsCommit->snapshot;

    std::vector<std::string> paths;
    for (std::size_t i = 0; i < baseSnapshot.size(); ++i) paths.push_back(baseSnapshot[i].path);
    for (std::size_t i = 0; i < oursSnapshot.size(); ++i) paths.push_back(oursSnapshot[i].path);
    for (std::size_t i = 0; i < theirsSnapshot.size(); ++i) paths.push_back(theirsSnapshot[i].path);
    std::sort(paths.begin(), paths.end());
    paths.erase(std::unique(paths.begin(), paths.end()), paths.end());

    std::vector<FileSnapshot> mergedSnapshot;
    std::vector<std::string> conflictPaths;
    for (std::size_t i = 0; i < paths.size(); ++i) {
        const FileSnapshot* baseEntry = findSnapshot(baseSnapshot, paths[i]);
        const FileSnapshot* oursEntry = findSnapshot(oursSnapshot, paths[i]);
        const FileSnapshot* theirsEntry = findSnapshot(theirsSnapshot, paths[i]);

        if (sameFile(oursEntry, theirsEntry)) {
            if (oursEntry != 0) mergedSnapshot.push_back(*oursEntry);
        } else if (sameFile(oursEntry, baseEntry)) {
            if (theirsEntry != 0) mergedSnapshot.push_back(*theirsEntry);
        } else if (sameFile(theirsEntry, baseEntry)) {
            if (oursEntry != 0) mergedSnapshot.push_back(*oursEntry);
        } else if (baseEntry != 0 && (oursEntry == 0 || theirsEntry == 0)) {
            result.messages.push_back("CONFLICT (modify/delete): " + paths[i]);
            conflictPaths.push_back(paths[i]);
            if (oursEntry != 0) mergedSnapshot.push_back(*oursEntry);
            else if (theirsEntry != 0) mergedSnapshot.push_back(*theirsEntry);
        } else if (oursEntry != 0 && theirsEntry != 0) {
            bool fileConflict = false;
            FileSnapshot mergedFile = mergeFileLines(baseEntry, oursEntry, theirsEntry,
                                                     branchName, fileConflict);
            mergedSnapshot.push_back(mergedFile);
            if (fileConflict) {
                result.messages.push_back("CONFLICT (content): Merge conflict in " + paths[i]);
                conflictPaths.push_back(paths[i]);
            }
        } else {
            // This branch is a defensive fallback for an unusual add/delete combination.
            result.messages.push_back("CONFLICT (modify/delete): " + paths[i]);
            conflictPaths.push_back(paths[i]);
            if (oursEntry != 0) mergedSnapshot.push_back(*oursEntry);
            else if (theirsEntry != 0) mergedSnapshot.push_back(*theirsEntry);
        }
    }
    sortSnapshots(mergedSnapshot);

    if (conflictPaths.empty() && (userName_.empty() || userEmail_.empty())) {
        throw std::string("Please configure both user.name and user.email before merging.");
    }

    // Keep untracked files safe: a merge must not silently overwrite them.
    checkUntrackedCollisions(repository, mergedSnapshot);

    std::vector<FileSnapshot> stagedResult = mergedSnapshot;
    for (std::size_t i = 0; i < conflictPaths.size(); ++i) {
        const FileSnapshot* oldHeadEntry = findSnapshot(oursSnapshot, conflictPaths[i]);
        if (oldHeadEntry == 0) eraseSnapshot(stagedResult, conflictPaths[i]);
        else upsertSnapshot(stagedResult, *oldHeadEntry);
    }
    sortSnapshots(stagedResult);

    applySnapshot(repository, mergedSnapshot);
    repository.staging() = stagedResult;

    if (!conflictPaths.empty()) {
        result.kind = MERGE_CONFLICTS;
        result.messages.push_back("Automatic merge failed; fix conflicts and then commit the result.");
        repository.beginMerge(branchName, theirsId, conflictPaths);
        return result;
    }

    const std::string mergeMessage = "Merge branch '" + branchName + "' into " +
                                     repository.branchName();
    result.commitId = repository.createCommit(mergeMessage, userName_, userEmail_, date,
                                              theirsId);
    result.kind = MERGE_AUTO_COMMITTED;
    result.messages.push_back(mergeMessage);
    return result;
}

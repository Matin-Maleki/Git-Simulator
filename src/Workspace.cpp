#include "Workspace.h"

#include <algorithm>
#include <string>
#include <vector>

bool RepositoryStatus::isClean() const {
    return staged.empty() && modifiedNotStaged.empty() && untracked.empty();
}

Workspace::Workspace() : userName_(""), userEmail_("") {
}

FileSystem& Workspace::fileSystem() {
    return fileSystem_;
}

const FileSystem& Workspace::fileSystem() const {
    return fileSystem_;
}

void Workspace::configureUserName(const std::string& name) {
    if (name.empty()) {
        throw std::string("User name cannot be empty.");
    }
    userName_ = name;
}

void Workspace::configureUserEmail(const std::string& email) {
    if (email.empty()) {
        throw std::string("User email cannot be empty.");
    }
    userEmail_ = email;
}

const std::string& Workspace::userName() const {
    return userName_;
}

const std::string& Workspace::userEmail() const {
    return userEmail_;
}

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
        if (files[i].path == path) {
            return &files[i];
        }
    }
    return 0;
}

FileSnapshot* Workspace::findSnapshot(std::vector<FileSnapshot>& files,
                                       const std::string& path) {
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (files[i].path == path) {
            return &files[i];
        }
    }
    return 0;
}

bool Workspace::sameSnapshot(const std::vector<FileSnapshot>& left,
                              const std::vector<FileSnapshot>& right) {
    if (left.size() != right.size()) {
        return false;
    }
    for (std::size_t i = 0; i < left.size(); ++i) {
        const FileSnapshot* other = findSnapshot(right, left[i].path);
        if (other == 0 || other->lines != left[i].lines) {
            return false;
        }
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
    if (existing != 0) {
        existing->lines = entry.lines;
    } else {
        files.push_back(entry);
    }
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
    if (directoryPrefix.empty()) {
        return true;
    }
    if (path == directoryPrefix) {
        return true;
    }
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
        return;
    }

    const Commit* head = repository.headCommit();
    const bool wasInStage = findSnapshot(repository.staging(), relative) != 0;
    const bool wasInHead = head != 0 && findSnapshot(head->snapshot, relative) != 0;
    if (!wasInStage && !wasInHead) {
        throw std::string("File is neither present in the working directory nor tracked: ") + fileName;
    }
    eraseSnapshot(repository.staging(), relative);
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
                if (presentPaths[j] == stagedPath) {
                    present = true;
                    break;
                }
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

    if (headEntry == 0) {
        eraseSnapshot(repository.staging(), relative);
    } else {
        upsertSnapshot(repository.staging(), *headEntry);
    }
}

bool Workspace::commit(const std::string& message, const std::string& date, int& newId) {
    if (userName_.empty() || userEmail_.empty()) {
        throw std::string("Please configure both user.name and user.email before committing.");
    }
    if (message.empty()) {
        throw std::string("Commit message cannot be empty.");
    }

    Repository& repository = requireRepository();
    const Commit* head = repository.headCommit();
    const std::vector<FileSnapshot> emptySnapshot;
    const std::vector<FileSnapshot>& headSnapshot = head == 0 ? emptySnapshot : head->snapshot;

    if (sameSnapshot(repository.staging(), headSnapshot)) {
        newId = 0;
        return false;
    }

    newId = repository.createCommit(message, userName_, userEmail_, date);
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
        if (stagedEntry == 0) {
            StatusItem item;
            item.path = headSnapshot[i].path;
            item.state = "deleted";
            result.staged.push_back(item);
        } else if (stagedEntry->lines != headSnapshot[i].lines) {
            StatusItem item;
            item.path = headSnapshot[i].path;
            item.state = "modified";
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

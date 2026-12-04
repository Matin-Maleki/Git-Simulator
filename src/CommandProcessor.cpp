#include "CommandProcessor.h"

#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

CommandProcessor::CommandProcessor() : running_(true) {
}

std::vector<std::string> CommandProcessor::tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::size_t index = 0;
    while (index < line.size()) {
        while (index < line.size() &&
               (line[index] == ' ' || line[index] == '\t' || line[index] == '\r')) ++index;
        if (index >= line.size()) break;

        if (line[index] == '"') {
            ++index;
            std::string token;
            bool closed = false;
            while (index < line.size()) {
                if (line[index] == '"') {
                    closed = true;
                    ++index;
                    break;
                }
                token += line[index++];
            }
            if (!closed) throw std::string("Unclosed quotation mark.");
            tokens.push_back(token);
        } else if (line[index] == '>') {
            if (index + 1 < line.size() && line[index + 1] == '>') {
                tokens.push_back(">>");
                index += 2;
            } else {
                tokens.push_back(">");
                ++index;
            }
        } else {
            std::size_t end = index;
            while (end < line.size() && line[end] != ' ' && line[end] != '\t' &&
                   line[end] != '\r' && line[end] != '>' && line[end] != '"') ++end;
            if (end == index) throw std::string("Invalid command syntax.");
            tokens.push_back(line.substr(index, end - index));
            index = end;
        }
    }
    return tokens;
}

std::string CommandProcessor::currentDateTime() {
    const std::time_t now = std::time(0);
    const std::tm* local = std::localtime(&now);
    if (local == 0) throw std::string("Could not read the current local time.");
    std::ostringstream output;
    output << (local->tm_year + 1900) << '-'
           << std::setfill('0') << std::setw(2) << (local->tm_mon + 1) << '-'
           << std::setw(2) << local->tm_mday << ' '
           << std::setw(2) << local->tm_hour << ':'
           << std::setw(2) << local->tm_min << ':'
           << std::setw(2) << local->tm_sec;
    return output.str();
}

void CommandProcessor::requireCount(const std::vector<std::string>& tokens,
                                    std::size_t expected,
                                    const std::string& usage) {
    if (tokens.size() != expected) throw std::string("Usage: ") + usage;
}

void CommandProcessor::run() {
    std::string line;
    while (running_) {
        std::cout << "$ ";
        if (!std::getline(std::cin, line)) break;
        try {
            execute(line);
        } catch (const std::string& error) {
            std::cout << "Error: " << error << '\n';
        } catch (const char* error) {
            std::cout << "Error: " << error << '\n';
        } catch (...) {
            std::cout << "Error: An unexpected error occurred.\n";
        }
    }
}

void CommandProcessor::execute(const std::string& line) {
    const std::vector<std::string> tokens = tokenize(line);
    if (tokens.empty()) return;

    const std::string& command = tokens[0];
    if (command == "exit") {
        requireCount(tokens, 1, "exit");
        running_ = false;
    } else if (command == "pwd") {
        requireCount(tokens, 1, "pwd");
        std::cout << workspace_.fileSystem().currentPath() << '\n';
    } else if (command == "mkdir") {
        requireCount(tokens, 2, "mkdir <DIRECTORY_NAME>");
        workspace_.fileSystem().makeDirectory(tokens[1]);
    } else if (command == "cd") {
        requireCount(tokens, 2, "cd <DIRECTORY_ADDRESS>");
        workspace_.fileSystem().changeDirectory(tokens[1]);
    } else if (command == "ls") {
        requireCount(tokens, 1, "ls");
        const std::vector<std::string> names = workspace_.fileSystem().listCurrentDirectory();
        for (std::size_t i = 0; i < names.size(); ++i) std::cout << names[i] << '\n';
    } else if (command == "touch") {
        requireCount(tokens, 2, "touch <FILE_NAME>");
        workspace_.fileSystem().touchFile(tokens[1]);
    } else if (command == "echo") {
        requireCount(tokens, 4, "echo \"<TEXT>\" > <FILE_NAME> or echo \"<TEXT>\" >> <FILE_NAME>");
        if (tokens[2] != ">" && tokens[2] != ">>") {
            throw std::string("Expected '>' or '>>' after the text.");
        }
        workspace_.fileSystem().writeFile(tokens[3], tokens[1], tokens[2] == ">>");
    } else if (command == "cat") {
        requireCount(tokens, 2, "cat <FILE_NAME>");
        const std::vector<std::string> lines = workspace_.fileSystem().readFile(tokens[1]);
        for (std::size_t i = 0; i < lines.size(); ++i) std::cout << lines[i] << '\n';
    } else if (command == "rm") {
        requireCount(tokens, 2, "rm <FILE_NAME>");
        workspace_.fileSystem().removeFile(tokens[1]);
    } else if (command == "git") {
        executeGit(tokens);
    } else {
        throw std::string("Unknown command: ") + command;
    }
}

void CommandProcessor::executeGit(const std::vector<std::string>& tokens) {
    if (tokens.size() < 2) throw std::string("Usage: git <command>");
    const std::string& subcommand = tokens[1];

    if (subcommand == "config") {
        requireCount(tokens, 4, "git config user.name \"<USERNAME>\" or git config user.email \"<EMAIL>\"");
        if (tokens[2] == "user.name") workspace_.configureUserName(tokens[3]);
        else if (tokens[2] == "user.email") workspace_.configureUserEmail(tokens[3]);
        else throw std::string("Supported configuration keys are user.name and user.email.");
    } else if (subcommand == "init") {
        requireCount(tokens, 2, "git init");
        workspace_.initializeRepository();
        std::cout << "Initialized empty repository in "
                  << workspace_.fileSystem().currentPath() << '\n';
    } else if (subcommand == "add") {
        requireCount(tokens, 3, "git add <FILE_NAME|.>");
        if (tokens[2] == ".") workspace_.addCurrentDirectory();
        else workspace_.addFile(tokens[2]);
    } else if (subcommand == "reset") {
        requireCount(tokens, 3, "git reset <FILE_NAME>");
        workspace_.resetFile(tokens[2]);
    } else if (subcommand == "commit") {
        requireCount(tokens, 4, "git commit -m \"<MESSAGE>\"");
        if (tokens[2] != "-m") throw std::string("Usage: git commit -m \"<MESSAGE>\"");
        int newId = 0;
        const bool created = workspace_.commit(tokens[3], currentDateTime(), newId);
        if (!created) {
            const RepositoryStatus currentStatus = workspace_.status();
            if (currentStatus.isClean()) std::cout << "nothing to commit, working tree clean\n";
            else std::cout << "no changes added to commit\n";
            return;
        }
        const Repository& repository = workspace_.requireRepository();
        std::cout << '[' << repository.branchName() << ' ' << newId << "] "
                  << tokens[3] << '\n';
    } else if (subcommand == "status") {
        requireCount(tokens, 2, "git status");
        printStatus();
    } else if (subcommand == "log") {
        requireCount(tokens, 2, "git log");
        printLog();
    } else if (subcommand == "branch") {
        const Repository& repository = workspace_.requireRepository();
        if (tokens.size() == 2) {
            const std::vector<Branch> branches = workspace_.listBranches();
            for (std::size_t i = 0; i < branches.size(); ++i) {
                if (!repository.isDetached() && branches[i].name == repository.branchName()) {
                    std::cout << "* ";
                } else {
                    std::cout << "  ";
                }
                std::cout << branches[i].name << '\n';
            }
        } else if (tokens.size() == 3 && tokens[2] == "-d") {
            throw std::string("Usage: git branch -d <BRANCH_NAME>");
        } else if (tokens.size() == 4 && tokens[2] == "-d") {
            workspace_.deleteBranch(tokens[3]);
            std::cout << "Deleted branch " << tokens[3] << ".\n";
        } else if (tokens.size() == 3) {
            workspace_.createBranch(tokens[2]);
        } else {
            throw std::string("Usage: git branch [<BRANCH_NAME>] or git branch -d <BRANCH_NAME>");
        }
    } else if (subcommand == "checkout") {
        requireCount(tokens, 3, "git checkout <BRANCH_NAME|COMMIT_ID>");
        const Repository& repository = workspace_.requireRepository();
        if (repository.hasBranch(tokens[2])) {
            const bool alreadyOn = workspace_.checkoutBranch(tokens[2]);
            if (alreadyOn) std::cout << "Already on '" << tokens[2] << "'\n";
            else std::cout << "Switched to branch '" << tokens[2] << "'\n";
        } else {
            bool digitsOnly = !tokens[2].empty();
            for (std::size_t i = 0; i < tokens[2].size(); ++i) {
                if (tokens[2][i] < '0' || tokens[2][i] > '9') {
                    digitsOnly = false;
                    break;
                }
            }
            std::istringstream parser(tokens[2]);
            int commitId = 0;
            if (!digitsOnly || !(parser >> commitId) || commitId <= 0) {
                throw std::string("Branch does not exist: ") + tokens[2];
            }
            workspace_.checkoutCommit(commitId);
            std::cout << "HEAD is now at " << commitId << '\n';
        }
    } else if (subcommand == "diff") {
        requireCount(tokens, 3, "git diff <FILE_NAME>");
        std::vector<std::string> output;
        workspace_.diffFile(tokens[2], output);
        for (std::size_t i = 0; i < output.size(); ++i) std::cout << output[i] << '\n';
    } else if (subcommand == "merge") {
        requireCount(tokens, 3, "git merge <BRANCH_NAME>");
        const MergeResult result = workspace_.mergeBranch(tokens[2], currentDateTime());
        if (result.kind == MERGE_ALREADY_UP_TO_DATE) {
            std::cout << "Already up to date.\n";
        } else if (result.kind == MERGE_FAST_FORWARD) {
            std::cout << "Fast-forward\n";
        } else if (result.kind == MERGE_AUTO_COMMITTED) {
            const Repository& repository = workspace_.requireRepository();
            std::cout << '[' << repository.branchName() << ' ' << result.commitId << "] "
                      << result.messages[0] << '\n';
        } else {
            for (std::size_t i = 0; i < result.messages.size(); ++i) {
                std::cout << result.messages[i] << '\n';
            }
        }
    } else {
        throw std::string("Unknown git command: ") + subcommand;
    }
}

void CommandProcessor::printStatus() const {
    const Repository& repository = workspace_.requireRepository();
    const RepositoryStatus currentStatus = workspace_.status();
    if (repository.isDetached()) std::cout << "HEAD detached at " << repository.headId() << "\n";
    else std::cout << "On branch " << repository.branchName() << "\n";

    if (!currentStatus.staged.empty()) {
        std::cout << "\nStaged changes:\n";
        for (std::size_t i = 0; i < currentStatus.staged.size(); ++i) {
            std::cout << "    " << currentStatus.staged[i].state << ": "
                      << currentStatus.staged[i].path << '\n';
        }
    }
    if (!currentStatus.modifiedNotStaged.empty()) {
        std::cout << "\nModified (not staged):\n";
        for (std::size_t i = 0; i < currentStatus.modifiedNotStaged.size(); ++i) {
            std::cout << "    " << currentStatus.modifiedNotStaged[i].state << ": "
                      << currentStatus.modifiedNotStaged[i].path << '\n';
        }
    }
    if (!currentStatus.untracked.empty()) {
        std::cout << "\nUntracked files:\n";
        for (std::size_t i = 0; i < currentStatus.untracked.size(); ++i) {
            std::cout << "    " << currentStatus.untracked[i].path << '\n';
        }
    }
    if (currentStatus.isClean()) std::cout << "\nnothing to commit, working tree clean\n";
}

void CommandProcessor::printLog() const {
    const Repository& repository = workspace_.requireRepository();
    const std::vector<const Commit*> history = repository.historyFromHead();
    if (history.empty()) throw std::string("No commits yet.");
    for (std::size_t i = 0; i < history.size(); ++i) {
        if (i != 0) std::cout << '\n';
        const Commit* commit = history[i];
        std::cout << "commit " << commit->id << '\n'
                  << "Author: " << commit->authorName << " <"
                  << commit->authorEmail << ">\n"
                  << "Date: " << commit->date << "\n\n"
                  << "    " << commit->message << '\n';
    }
}

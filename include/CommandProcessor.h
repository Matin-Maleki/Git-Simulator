#ifndef COMMAND_PROCESSOR_H
#define COMMAND_PROCESSOR_H

#include "Workspace.h"

#include <string>
#include <vector>

class CommandProcessor {
public:
    CommandProcessor();
    void run();

private:
    Workspace workspace_;
    bool running_;

    static std::vector<std::string> tokenize(const std::string& line);
    static std::string currentDateTime();
    static void requireCount(const std::vector<std::string>& tokens,
                             std::size_t expected,
                             const std::string& usage);
    void execute(const std::string& line);
    void executeGit(const std::vector<std::string>& tokens);
    void printStatus() const;
    void printLog() const;
};

#endif

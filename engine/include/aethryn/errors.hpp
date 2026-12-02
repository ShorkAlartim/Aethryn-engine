#pragma once

#include <stdexcept>
#include <string>

namespace aethryn {

class SourceError : public std::runtime_error {
public:
    SourceError(std::string message, int line, int column)
        : std::runtime_error(std::move(message)), line_(line), column_(column) {}

    int line() const { return line_; }
    int column() const { return column_; }

private:
    int line_ = 0;
    int column_ = 0;
};

class LexError : public SourceError {
public:
    using SourceError::SourceError;
};

class ParseError : public SourceError {
public:
    using SourceError::SourceError;
};

class RuntimeError : public SourceError {
public:
    RuntimeError(std::string message, int line)
        : SourceError(std::move(message), line, 0) {}
};

} // namespace aethryn

#include "StringUtils.h"

std::string trimSpaces(const std::string &text) {
    size_t start = text.find_first_not_of(' ');
    if (start == std::string::npos) {
        return "";
    }
    size_t end = text.find_last_not_of(' ');
    return text.substr(start, end - start + 1);
}

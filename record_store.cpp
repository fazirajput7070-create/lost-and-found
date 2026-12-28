#include "record_store.h"

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

std::string dataFilePath() {
    const char* configuredPath = std::getenv("DATA_FILE");
    return configuredPath && configuredPath[0] != '\0'
               ? configuredPath
               : "lost_found_data.txt";
}

bool validType(const std::string& type) {
    return type == "Lost" || type == "Found";
}

bool validStatus(const std::string& status) {
    return status == "Open" || status == "Resolved";
}

bool loadRecords(Record records[], int& count, std::string& message) {
    count = 0;
    message.clear();
    const std::string filePath = dataFilePath();
    std::ifstream input(filePath);
    if (!input) {
        std::error_code fileError;
        const bool fileExists =
            std::filesystem::exists(filePath, fileError);
        if (fileError) {
            message = "Could not check whether " + filePath + " exists.";
            return false;
        }
        if (!fileExists) {
            return true;
        }
        message = "Could not read " + filePath + ".";
        return false;
    }

    std::string line;
    int skippedLines = 0;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        std::string idText;
        Record record;
        char extraCharacter;

        if (!std::getline(row, idText, '|') ||
            !std::getline(row, record.type, '|') ||
            !std::getline(row, record.item, '|') ||
            !std::getline(row, record.location, '|') ||
            !std::getline(row, record.date, '|') ||
            !std::getline(row, record.contact, '|') ||
            !std::getline(row, record.status) ||
            row >> extraCharacter) {
            ++skippedLines;
            continue;
        }

        std::istringstream idParser(idText);
        if (!(idParser >> record.id) || record.id < 1 ||
            (idParser >> extraCharacter) || !validType(record.type) ||
            !validStatus(record.status) || count == MAX_RECORDS) {
            ++skippedLines;
            continue;
        }

        records[count] = record;
        ++count;
    }

    if (input.bad()) {
        message = "A problem occurred while reading " + filePath + ".";
        return false;
    }
    if (skippedLines > 0) {
        message = "Skipped " + std::to_string(skippedLines) +
                  " invalid or excess record(s).";
    }
    return true;
}

bool saveRecords(const Record records[], int count, std::string& message) {
    message.clear();
    const std::string filePath = dataFilePath();
    std::ofstream output(filePath);
    if (!output) {
        message = "Could not open " + filePath +
                  " for writing. Check the folder permissions.";
        return false;
    }

    for (int i = 0; i < count; ++i) {
        output << records[i].id << '|'
               << records[i].type << '|'
               << records[i].item << '|'
               << records[i].location << '|'
               << records[i].date << '|'
               << records[i].contact << '|'
               << records[i].status << '\n';
    }

    if (!output) {
        message = "A problem occurred while writing " + filePath + ".";
        return false;
    }
    return true;
}

int findRecordById(const Record records[], int count, int id) {
    for (int i = 0; i < count; ++i) {
        if (records[i].id == id) {
            return i;
        }
    }
    return -1;
}

int nextRecordId(const Record records[], int count) {
    int largestId = 0;
    for (int i = 0; i < count; ++i) {
        if (records[i].id > largestId) {
            largestId = records[i].id;
        }
    }
    return largestId + 1;
}

std::vector<std::string> tokenize(const std::string& text) {
    std::string normalized;
    normalized.reserve(text.size());
    for (unsigned char character : text) {
        if (std::isalnum(character)) {
            normalized += static_cast<char>(std::tolower(character));
        } else {
            normalized += ' ';
        }
    }

    std::istringstream words(normalized);
    std::vector<std::string> tokens;
    std::string word;
    while (words >> word) {
        bool alreadyAdded = false;
        for (const std::string& token : tokens) {
            if (token == word) {
                alreadyAdded = true;
                break;
            }
        }
        if (!alreadyAdded) {
            tokens.push_back(word);
        }
    }
    return tokens;
}

double wordSimilarity(const std::string& first, const std::string& second) {
    const std::vector<std::string> firstWords = tokenize(first);
    const std::vector<std::string> secondWords = tokenize(second);
    if (firstWords.empty() || secondWords.empty()) {
        return 0.0;
    }

    int commonWords = 0;
    for (const std::string& firstWord : firstWords) {
        for (const std::string& secondWord : secondWords) {
            if (firstWord == secondWord) {
                ++commonWords;
                break;
            }
        }
    }

    const int totalUniqueWords =
        static_cast<int>(firstWords.size() + secondWords.size()) - commonWords;
    return static_cast<double>(commonWords) / totalUniqueWords;
}

int calculateMatchScore(const Record& lost, const Record& found) {
    const double itemScore = wordSimilarity(lost.item, found.item);
    const double locationScore = wordSimilarity(lost.location, found.location);
    const double dateScore =
        !lost.date.empty() && lost.date == found.date ? 1.0 : 0.0;
    const double total = itemScore * 60.0 + locationScore * 30.0 +
                         dateScore * 10.0;
    return static_cast<int>(total + 0.5);
}

int findTopMatches(const Record records[], int count, Match matches[],
                   int capacity, int minimumScore) {
    int matchCount = 0;
    if (capacity <= 0) {
        return matchCount;
    }

    for (int lostIndex = 0; lostIndex < count; ++lostIndex) {
        if (records[lostIndex].type != "Lost" ||
            records[lostIndex].status != "Open") {
            continue;
        }
        for (int foundIndex = 0; foundIndex < count; ++foundIndex) {
            if (records[foundIndex].type != "Found" ||
                records[foundIndex].status != "Open") {
                continue;
            }

            const int score =
                calculateMatchScore(records[lostIndex], records[foundIndex]);
            if (score < minimumScore) {
                continue;
            }

            int position = 0;
            while (position < matchCount &&
                   matches[position].percentage >= score) {
                ++position;
            }
            if (position >= capacity) {
                continue;
            }

            const int lastIndex =
                matchCount < capacity ? matchCount : capacity - 1;
            for (int i = lastIndex; i > position; --i) {
                matches[i] = matches[i - 1];
            }
            matches[position] = {lostIndex, foundIndex, score};
            if (matchCount < capacity) {
                ++matchCount;
            }
        }
    }

    return matchCount;
}

#ifndef RECORD_STORE_H
#define RECORD_STORE_H

#include <string>

constexpr int MAX_RECORDS = 200;

struct Record {
    int id;
    std::string type;
    std::string item;
    std::string location;
    std::string date;
    std::string contact;
    std::string status;
};

struct Match {
    int lostIndex;
    int foundIndex;
    int percentage;
};

std::string dataFilePath();
bool validType(const std::string& type);
bool validStatus(const std::string& status);
bool loadRecords(Record records[], int& count, std::string& message);
bool saveRecords(const Record records[], int count, std::string& message);
int findRecordById(const Record records[], int count, int id);
int nextRecordId(const Record records[], int count);
int findTopMatches(const Record records[], int count, Match matches[],
                   int capacity, int minimumScore);

#endif

#include "record_store.h"

#include <iostream>
#include <sstream>
#include <string>

int readInteger(const std::string& prompt, int minimum, int maximum) {
    std::string input;
    int value;

    while (true) {
        std::cout << prompt;
        std::getline(std::cin, input);
        std::istringstream parser(input);
        char extraCharacter;

        if (parser >> value && !(parser >> extraCharacter) &&
            value >= minimum && value <= maximum) {
            return value;
        }

        std::cout << "Please enter a whole number from " << minimum
                  << " to " << maximum << ".\n";
    }
}

std::string readText(const std::string& prompt) {
    std::string value;

    while (true) {
        std::cout << prompt;
        std::getline(std::cin, value);

        if (value.empty()) {
            std::cout << "This field cannot be empty.\n";
        } else if (value.find('|') != std::string::npos) {
            std::cout << "Please do not use the | character.\n";
        } else {
            return value;
        }
    }
}

void displayRecord(const Record& record) {
    std::cout << "\nID: " << record.id
              << "\nType: " << record.type
              << "\nItem: " << record.item
              << "\nLocation: " << record.location
              << "\nDate: " << record.date
              << "\nContact: " << record.contact
              << "\nStatus: " << record.status << "\n";
}

void saveFromConsole(const Record records[], int count) {
    std::string message;
    if (!saveRecords(records, count, message)) {
        std::cout << "Error: " << message << '\n';
    }
}

void addRecord(Record records[], int& count) {
    if (count == MAX_RECORDS) {
        std::cout << "The record list is full. Delete a record before "
                     "adding another.\n";
        return;
    }

    Record record;
    record.id = nextRecordId(records, count);
    std::cout << "1. Lost\n2. Found\n";
    record.type = readInteger("Choose record type: ", 1, 2) == 1
                      ? "Lost"
                      : "Found";
    record.item = readText("Item name and description: ");
    record.location = readText("Location: ");
    record.date = readText("Date (for example, 2026-12-27): ");
    record.contact = readText("Contact details: ");
    record.status = "Open";

    records[count] = record;
    ++count;

    std::cout << "Record added with ID " << record.id << ".\n";
    saveFromConsole(records, count);
}

void displayAllRecords(const Record records[], int count) {
    if (count == 0) {
        std::cout << "There are no records to display.\n";
        return;
    }

    for (int i = 0; i < count; ++i) {
        displayRecord(records[i]);
    }
}

void searchRecords(const Record records[], int count) {
    if (count == 0) {
        std::cout << "There are no records to search.\n";
        return;
    }

    std::cout << "1. Search by ID\n2. Search by item or location keyword\n";
    int choice = readInteger("Choose search type: ", 1, 2);

    if (choice == 1) {
        int id = readInteger("Enter record ID: ", 1, 2147483647);
        int index = findRecordById(records, count, id);
        if (index == -1) {
            std::cout << "No record found with that ID.\n";
        } else {
            displayRecord(records[index]);
        }
        return;
    }

    std::string keyword = readText("Enter a keyword: ");
    bool found = false;
    for (int i = 0; i < count; ++i) {
        if (records[i].item.find(keyword) != std::string::npos ||
            records[i].location.find(keyword) != std::string::npos) {
            displayRecord(records[i]);
            found = true;
        }
    }
    if (!found) {
        std::cout << "No matching records found.\n";
    }
}

void updateRecord(Record records[], int count) {
    if (count == 0) {
        std::cout << "There are no records to update.\n";
        return;
    }

    int id = readInteger("Enter the ID of the record to update: ",
                         1, 2147483647);
    int index = findRecordById(records, count, id);
    if (index == -1) {
        std::cout << "No record found with that ID.\n";
        return;
    }

    std::cout << "1. Lost\n2. Found\n";
    records[index].type = readInteger("Choose record type: ", 1, 2) == 1
                              ? "Lost"
                              : "Found";
    records[index].item = readText("Item name and description: ");
    records[index].location = readText("Location: ");
    records[index].date = readText("Date (for example, 2026-12-27): ");
    records[index].contact = readText("Contact details: ");
    std::cout << "1. Open\n2. Resolved\n";
    records[index].status =
        readInteger("Choose status: ", 1, 2) == 1 ? "Open" : "Resolved";

    std::cout << "Record updated.\n";
    saveFromConsole(records, count);
}

void deleteRecord(Record records[], int& count) {
    if (count == 0) {
        std::cout << "There are no records to delete.\n";
        return;
    }

    int id = readInteger("Enter the ID of the record to delete: ",
                         1, 2147483647);
    int index = findRecordById(records, count, id);
    if (index == -1) {
        std::cout << "No record found with that ID.\n";
        return;
    }

    if (readInteger("Delete this record? (1 = Yes, 2 = No): ", 1, 2) == 2) {
        std::cout << "Deletion cancelled.\n";
        return;
    }

    for (int i = index; i < count - 1; ++i) {
        records[i] = records[i + 1];
    }
    --count;

    std::cout << "Record deleted.\n";
    saveFromConsole(records, count);
}

void showSummary(const Record records[], int count) {
    int totals[2][2] = {};

    for (int i = 0; i < count; ++i) {
        int typeIndex = records[i].type == "Lost" ? 0 : 1;
        int statusIndex = records[i].status == "Open" ? 0 : 1;
        ++totals[typeIndex][statusIndex];
    }

    std::cout << "\nSummary (rows: Lost, Found; columns: Open, Resolved)\n"
              << "Lost:  " << totals[0][0] << " open, "
              << totals[0][1] << " resolved\n"
              << "Found: " << totals[1][0] << " open, "
              << totals[1][1] << " resolved\n"
              << "Total records: " << count << "\n";
}

int main() {
    Record records[MAX_RECORDS];
    int count = 0;
    std::string message;
    if (!loadRecords(records, count, message)) {
        std::cout << "Error: " << message << '\n';
    } else {
        std::cout << count << " record(s) loaded.\n";
        if (!message.empty()) {
            std::cout << "Warning: " << message << '\n';
        }
    }

    bool running = true;
    do {
        std::cout << "\n=== University Lost and Found System ===\n"
                  << "1. Add a lost or found record\n"
                  << "2. Display all records\n"
                  << "3. Search records\n"
                  << "4. Update a record\n"
                  << "5. Delete a record\n"
                  << "6. Show summary\n"
                  << "7. Save and exit\n";

        int choice = readInteger("Choose an option: ", 1, 7);
        switch (choice) {
            case 1:
                addRecord(records, count);
                break;
            case 2:
                displayAllRecords(records, count);
                break;
            case 3:
                searchRecords(records, count);
                break;
            case 4:
                updateRecord(records, count);
                break;
            case 5:
                deleteRecord(records, count);
                break;
            case 6:
                showSummary(records, count);
                break;
            case 7:
                if (saveRecords(records, count, message)) {
                    std::cout << "Data saved. Goodbye.\n";
                    running = false;
                } else {
                    std::cout << "Error: " << message << '\n';
                }
                break;
        }
    } while (running);

    return 0;
}
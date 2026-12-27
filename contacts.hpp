// contacts.hpp: what Keep in Touch can do. contacts.cpp holds the code, menu.cpp the menu (done), main.cpp
// starts the program and check.cpp tests it. The guide explains every TODO step by step.
#pragma once

#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

// One person in the book. A name and a phone number of 10 digits are needed; email and address may be
// empty. An address may hold commas and double quotes: "Sai Krupa", 4th Cross, Jayanagar, Bengaluru 560011
struct Contact {
    std::string name;
    std::string phone;
    std::string email;
    std::string address;
};

// What add() and update() report: ok, and a sentence to show the person either way.
struct Outcome {
    bool ok = false;
    std::string text;
};

// Done: text without the spaces, tabs and \r at either end, and text in small letters.
std::string trim(const std::string& text);
std::string lower(std::string text);

// TODO 1: the fields of one line of a CSV file. A comma ends a field, except inside double quotes, and two
// double quotes inside quotes stand for one: Meera,"Flat 4, ""Lotus""" gives Meera and Flat 4, "Lotus".
// Throws std::runtime_error("a quote is not closed") when a quoted field never ends.
std::vector<std::string> split_csv(const std::string& line);

// TODO 2: text written as one CSV field: as it is, or in double quotes with every " doubled when it holds
// a comma or a double quote, or starts or ends with a space.
std::string csv_field(const std::string& text);

// TODO 3: what is wrong with a contact, as a sentence for the person; "" when nothing is.
std::string problem_with(const Contact& contact);

// The contacts, in a std::vector kept in name order: A to Z, small and capital letters alike.
class ContactBook {
public:
    // TODO 4: add a contact, change the one at index, delete the one at index. index counts from 0.
    Outcome add(const Contact& contact);
    Outcome update(std::size_t index, const Contact& changed);
    std::string remove(std::size_t index);

    // TODO 5: the indexes of the contacts that match text: part of the name, in any letters, or digits
    // that are part of the phone number. Blank text matches nothing.
    std::vector<std::size_t> find(const std::string& text) const;

    // TODO 6: replace the book with the contacts in the CSV file at path. false when there is no such
    // file yet. Throws std::runtime_error, naming the line, when a line cannot be used.
    bool load(const std::string& path);

    // TODO 7: write the whole book to path as CSV, header first. Throws std::runtime_error if it cannot.
    void save(const std::string& path) const;

    // Done: how many contacts there are, and one of them (index 0 is the first in name order).
    std::size_t size() const { return contacts_.size(); }
    const Contact& at(std::size_t index) const { return contacts_.at(index); }

private:
    std::vector<Contact> contacts_;

    // TODO 4 as well: put contacts_ in name order.
    void sort_by_name();
};

// The menu, in menu.cpp (done): reads from in, writes to out, keeps the book in the file at path.
int run(std::istream& in, std::ostream& out, const std::string& path);

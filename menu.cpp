// menu.cpp: Keep in Touch's menu, written for you. It only talks to the person: every decision is made by
// ContactBook and the functions in contacts.cpp. Read it to see how your functions are used.
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>

#include "contacts.hpp"

namespace {

const char* const kMenu =
    "\n"
    "  1  List all contacts\n"
    "  2  Find by name or phone\n"
    "  3  Add a contact\n"
    "  4  Edit a contact\n"
    "  5  Delete a contact\n"
    "  0  Save and exit\n";

// One answer from the person, trimmed, or std::nullopt when the typing has ended.
std::optional<std::string> ask(std::istream& in, std::ostream& out, const std::string& prompt) {
    out << prompt;
    std::string line;
    if (!std::getline(in, line)) return std::nullopt;
    return trim(line);
}

// A phone number as typed, without the spaces and dashes people put in: 90000-31415 is 9000031415.
std::string phone_digits(const std::string& typed) {
    std::string digits;
    for (char c : typed)
        if (c != ' ' && c != '-') digits += c;
    return digits;
}

// One contact as a short card.
void show_card(std::ostream& out, const Contact& c) {
    out << "  " << c.name << "\n"
        << "    Phone    " << c.phone << "\n";
    if (!c.email.empty()) out << "    Email    " << c.email << "\n";
    if (!c.address.empty()) out << "    Address  " << c.address << "\n";
}

// One contact on one line, for lists.
void show_line(std::ostream& out, const Contact& c) {
    out << std::left << std::setw(24) << c.name << c.phone << "  " << c.email << std::right << "\n";
}

// 1: every contact, one line each.
void list_all(std::ostream& out, const ContactBook& book) {
    for (std::size_t i = 0; i < book.size(); ++i) {
        out << "  ";
        show_line(out, book.at(i));
    }
    out << book.size() << (book.size() == 1 ? " contact.\n" : " contacts.\n");
}

// 2: the contacts that match, as cards. false when the typing ended.
bool find_contacts(std::istream& in, std::ostream& out, const ContactBook& book) {
    std::optional<std::string> text = ask(in, out, "Name or phone: ");
    if (!text) return false;
    std::vector<std::size_t> found = book.find(*text);
    for (std::size_t index : found) show_card(out, book.at(index));
    out << found.size() << (found.size() == 1 ? " contact found.\n" : " contacts found.\n");
    return true;
}

// 3: a new contact. false when the typing ended.
bool add_contact(std::istream& in, std::ostream& out, ContactBook& book) {
    Contact c;
    std::optional<std::string> answer = ask(in, out, "Name: ");
    if (!answer) return false;
    c.name = *answer;
    if (!(answer = ask(in, out, "Phone (10 digits): "))) return false;
    c.phone = phone_digits(*answer);
    if (!(answer = ask(in, out, "Email (Enter for none): "))) return false;
    c.email = *answer;
    if (!(answer = ask(in, out, "Address (Enter for none): "))) return false;
    c.address = *answer;
    Outcome done = book.add(c);
    out << (done.ok ? "" : "Not added: ") << done.text << "\n";
    return true;
}

// The contact the person means, for 4 and 5: found by name or phone, and picked from a list when several
// match. std::nullopt when none is picked; ended becomes true when the typing ended.
std::optional<std::size_t> pick(std::istream& in, std::ostream& out, const ContactBook& book, bool& ended) {
    std::optional<std::string> text = ask(in, out, "Name or phone of the contact: ");
    if (!text) {
        ended = true;
        return std::nullopt;
    }
    std::vector<std::size_t> found = book.find(*text);
    if (found.empty()) {
        out << "No contact matches " << *text << ".\n";
        return std::nullopt;
    }
    if (found.size() == 1) return found[0];
    if (found.size() > 20) {
        out << found.size() << " contacts match " << *text << ": type more of the name.\n";
        return std::nullopt;
    }
    out << found.size() << " contacts match:\n";
    for (std::size_t i = 0; i < found.size(); ++i) {
        out << "  " << std::setw(2) << i + 1 << "  ";
        show_line(out, book.at(found[i]));
    }
    std::string range = "1-" + std::to_string(found.size());
    for (;;) {
        std::optional<std::string> answer = ask(in, out, "Which one? (" + range + "): ");
        if (!answer) {
            ended = true;
            return std::nullopt;
        }
        if (answer->size() <= 2 && !answer->empty() &&
            answer->find_first_not_of("0123456789") == std::string::npos) {
            std::size_t n = std::stoul(*answer);
            if (n >= 1 && n <= found.size()) return found[n - 1];
        }
        out << "Type a number from " << range << ".\n";
    }
}

// Asks for one field of a contact being edited. Enter keeps it, a single - empties it.
bool edit_field(std::istream& in, std::ostream& out, const std::string& label, std::string& field) {
    std::optional<std::string> answer = ask(in, out, label + " [" + field + "]: ");
    if (!answer) return false;
    if (*answer == "-") field.clear();
    else if (!answer->empty()) field = *answer;
    return true;
}

// 4: edit a contact. false when the typing ended.
bool edit_contact(std::istream& in, std::ostream& out, ContactBook& book) {
    bool ended = false;
    std::optional<std::size_t> index = pick(in, out, book, ended);
    if (!index) return !ended;
    Contact c = book.at(*index);
    out << "Press Enter to keep what is in brackets, or type - to empty it.\n";
    if (!edit_field(in, out, "Name", c.name) || !edit_field(in, out, "Phone", c.phone) ||
        !edit_field(in, out, "Email", c.email) || !edit_field(in, out, "Address", c.address))
        return false;
    c.phone = phone_digits(c.phone);
    Outcome done = book.update(*index, c);
    out << (done.ok ? "" : "Not changed: ") << done.text << "\n";
    return true;
}

// 5: delete a contact, after asking. false when the typing ended.
bool delete_contact(std::istream& in, std::ostream& out, ContactBook& book) {
    bool ended = false;
    std::optional<std::size_t> index = pick(in, out, book, ended);
    if (!index) return !ended;
    const Contact& c = book.at(*index);
    std::optional<std::string> answer = ask(in, out, "Delete " + c.name + " (" + c.phone + ")? (y/n): ");
    if (!answer) return false;
    if (lower(*answer) == "y" || lower(*answer) == "yes") out << book.remove(*index) << "\n";
    else out << "Kept " << c.name << ".\n";
    return true;
}

}  // namespace

int run(std::istream& in, std::ostream& out, const std::string& path) {
    ContactBook book;
    try {
        if (book.load(path))
            out << "Keep in Touch: " << book.size() << " contacts, from " << path << "\n";
        else
            out << "Keep in Touch: there is no " << path << " yet, so the book starts empty.\n";
    } catch (const std::runtime_error& e) {
        out << "Keep in Touch cannot start: " << e.what() << "\n";
        return 1;
    }
    out << kMenu;
    for (bool going = true; going;) {
        std::optional<std::string> choice = ask(in, out, "\nChoose 0-5: ");
        if (!choice || *choice == "0") break;
        if (*choice == "1") {
            list_all(out, book);
        } else if (*choice == "2") {
            going = find_contacts(in, out, book);
        } else if (*choice == "3") {
            going = add_contact(in, out, book);
        } else if (*choice == "4") {
            going = edit_contact(in, out, book);
        } else if (*choice == "5") {
            going = delete_contact(in, out, book);
        } else {
            out << "Choose a number from 0 to 5." << kMenu;
        }
    }
    try {
        book.save(path);
    } catch (const std::runtime_error& e) {
        out << "\nNot saved: " << e.what() << "\n";
        return 1;
    }
    out << "\nSaved " << book.size() << (book.size() == 1 ? " contact" : " contacts") << " to " << path
        << ". Goodbye.\n";
    return 0;
}

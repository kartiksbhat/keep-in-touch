#include "contacts.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>

std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    std::size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::vector<std::string> split_csv(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (!quoted) {
            if (c == ',') {
                fields.push_back(field);
                field.clear();
            } else if (c == '"') {
                quoted = true;
            } else {
                field += c;
            }
        } else {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    field += '"';
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                field += c;
            }
        }
    }
    if (quoted) throw std::runtime_error("a quote is not closed");
    fields.push_back(field);
    return fields;
}

std::string csv_field(const std::string& text) {
    bool needs_quotes = text.find_first_of(",\"") != std::string::npos ||
                        (!text.empty() && (text.front() == ' ' || text.back() == ' '));
    if (!needs_quotes) return text;
    std::string out = "\"";
    for (char c : text) {
        if (c == '"') out += "\"\"";
        else out += c;
    }
    out += '"';
    return out;
}

std::string problem_with(const Contact& contact) {
    if (trim(contact.name).empty()) return "The name is empty.";
    if (trim(contact.phone).empty()) return "The phone number is empty.";
    if (contact.phone.size() != 10 || contact.phone.find_first_not_of("0123456789") != std::string::npos) {
        return contact.phone + " is not a phone number: type 10 digits.";
    }
    if (!contact.email.empty()) {
        std::size_t at = contact.email.find('@');
        bool bad = contact.email.find(' ') != std::string::npos ||
                   at == std::string::npos ||
                   at == 0 ||
                   contact.email.find('@', at + 1) != std::string::npos;
        if (!bad) {
            std::size_t dot = contact.email.find('.', at + 1);
            bad = dot == std::string::npos || dot == at + 1 || dot + 1 >= contact.email.size();
        }
        if (bad) return contact.email + " is not an email address.";
    }
    return "";
}

void ContactBook::sort_by_name() {
    std::sort(contacts_.begin(), contacts_.end(),
              [](const Contact& first, const Contact& second) {
                  return lower(first.name) < lower(second.name);
              });
}

Outcome ContactBook::add(const Contact& contact) {
    std::string problem = problem_with(contact);
    if (!problem.empty()) return {false, problem};
    for (const Contact& existing : contacts_) {
        if (existing.phone == contact.phone) {
            return {false, contact.phone + " is already saved for " + existing.name + "."};
        }
    }
    contacts_.push_back(contact);
    sort_by_name();
    return {true, "Added " + contact.name + "."};
}

Outcome ContactBook::update(std::size_t index, const Contact& changed) {
    std::string problem = problem_with(changed);
    if (!problem.empty()) return {false, problem};
    for (std::size_t i = 0; i < contacts_.size(); ++i) {
        if (i != index && contacts_[i].phone == changed.phone) {
            return {false, changed.phone + " is already saved for " + contacts_[i].name + "."};
        }
    }
    contacts_.at(index) = changed;
    sort_by_name();
    return {true, "Saved the changes to " + changed.name + "."};
}

std::string ContactBook::remove(std::size_t index) {
    std::string name = contacts_.at(index).name;
    contacts_.erase(contacts_.begin() + static_cast<std::ptrdiff_t>(index));
    return "Deleted " + name + ".";
}

std::vector<std::size_t> ContactBook::find(const std::string& text) const {
    std::string trimmed = trim(text);
    if (trimmed.empty()) return {};
    bool digits_only = trimmed.find_first_not_of("0123456789") == std::string::npos;
    std::string part = lower(trimmed);
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i < contacts_.size(); ++i) {
        if (digits_only) {
            if (contacts_[i].phone.find(trimmed) != std::string::npos) found.push_back(i);
        } else {
            if (lower(contacts_[i].name).find(part) != std::string::npos) found.push_back(i);
        }
    }
    return found;
}

bool ContactBook::load(const std::string& path) {
    contacts_.clear();
    std::ifstream file(path);
    if (!file) return false;
    std::string line;
    if (!std::getline(file, line) || trim(line) != "name,phone,email,address") {
        throw std::runtime_error(path + " line 1: the first line should be name,phone,email,address");
    }
    for (int number = 2; std::getline(file, line); ++number) {
        if (trim(line).empty()) continue;
        std::vector<std::string> fields;
        try {
            fields = split_csv(line);
        } catch (const std::runtime_error& e) {
            throw std::runtime_error(path + " line " + std::to_string(number) + ": " + e.what());
        }
        if (fields.size() != 4) {
            throw std::runtime_error(path + " line " + std::to_string(number) + ": expected 4 fields, found " +
                                     std::to_string(fields.size()));
        }
        Contact c{trim(fields[0]), trim(fields[1]), trim(fields[2]), trim(fields[3])};
        Outcome o = add(c);
        if (!o.ok) {
            throw std::runtime_error(path + " line " + std::to_string(number) + ": " + o.text);
        }
    }
    return true;
}

void ContactBook::save(const std::string& path) const {
    std::ofstream file(path);
    if (!file) throw std::runtime_error("Cannot write " + path);
    file << "name,phone,email,address\n";
    for (const Contact& c : contacts_) {
        file << csv_field(c.name) << ','
             << csv_field(c.phone) << ','
             << csv_field(c.email) << ','
             << csv_field(c.address) << '\n';
    }
    file.close();
    if (!file) throw std::runtime_error("Cannot write " + path);
}
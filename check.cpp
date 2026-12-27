// check.cpp: checks your code the way a reviewer would.
//
// Build it and run it in this folder (on Windows, type .\check instead of ./check):
//
//     g++ -std=c++17 -Wall -o check check.cpp contacts.cpp menu.cpp
//     ./check
//
// Each line says PASS or FAIL, and a FAIL line says what came back instead. Build check again after every
// change: it holds a copy of your code from the moment it was built. The checks type into your functions
// and read what they print, and checks that save files use temporary files, so your own files stay as they
// are. You do not need to change this file.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
#if defined(_WIN32)
#include <io.h>
#include <atomic>
#include <chrono>
#include <thread>
#else
#include <signal.h>
#include <unistd.h>
#endif

#include "contacts.hpp"

namespace kitcheck {

constexpr int kSeconds = 10;                      // the most time one check may take
constexpr std::size_t kMaxOutput = 200000;        // the most a check lets your code print

// ---------------------------------------------------------------- what a check can report
struct Failed : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct TooMuchOutput : std::runtime_error {
    TooMuchOutput() : std::runtime_error("") {}
};
struct TypingUsedUp : std::runtime_error {
    TypingUsedUp() : std::runtime_error("") {}
};
struct ReadKeyboard : std::runtime_error {
    ReadKeyboard() : std::runtime_error("") {}
};

void expect(bool ok, const std::string& message) {
    if (!ok) throw Failed(message);
}

// ---------------------------------------------------------------- how values look in a FAIL line
std::string show(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else if (c == '"') out += "\\\"";
        else out += c;
    }
    return out + "\"";
}
std::string show(const char* text) { return show(std::string(text)); }
std::string show(char c) { return std::string("'") + c + "'"; }
std::string show(bool b) { return b ? "true" : "false"; }
std::string show(double x) {
    if (std::isnan(x)) return "nan";
    if (std::isinf(x)) return x > 0 ? "inf" : "-inf";
    std::ostringstream s;
    s << std::setprecision(12) << x;
    return s.str();
}
template <class T>
std::enable_if_t<std::is_integral_v<T>, std::string> show(T value) { return std::to_string(value); }
template <class T>
std::string show(const std::optional<T>& value) { return value ? show(*value) : "nothing (std::nullopt)"; }
template <class T>
std::string show(const std::vector<T>& values) {
    std::string out = "{";
    for (std::size_t i = 0; i < values.size(); ++i) out += (i ? ", " : "") + show(values[i]);
    return out + "}";
}

// ---------------------------------------------------------------- text helpers
bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

int count(const std::string& text, const std::string& part) {
    int n = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

// The last few lines of a screen, to show in a FAIL line.
std::string tail(const std::string& screen, std::size_t n = 6) {
    std::vector<std::string> lines = lines_of(screen);
    while (!lines.empty() && lines.back().find_first_not_of(' ') == std::string::npos) lines.pop_back();
    if (lines.empty()) return "\n| (nothing was printed)";
    std::string out;
    for (std::size_t i = lines.size() > n ? lines.size() - n : 0; i < lines.size(); ++i) {
        std::string line = lines[i].size() > 88 ? lines[i].substr(0, 85) + "..." : lines[i];
        out += "\n| " + line;
    }
    return out;
}

bool near(double a, double b, double tolerance = 1e-9) {
    return std::fabs(a - b) <= tolerance * std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
}

// ---------------------------------------------------------------- files
std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw Failed("could not open " + path + ": run check in the starter folder (the one with check.cpp)");
    std::ostringstream text;
    text << file.rdbuf();
    std::string s = text.str();
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

void write_file(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
}

// A file in this folder for one check, deleted when the check ends. .gitignore keeps check-temp-* out of git.
struct TempFile {
    std::string path;
    explicit TempFile(const std::string& name, const std::string& text = "") : path("check-temp-" + name) {
        std::remove(path.c_str());
        if (!text.empty()) write_file(path, text);
    }
    ~TempFile() { std::remove(path.c_str()); }
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
};

// ---------------------------------------------------------------- a pretend keyboard and screen
// Screen collects what your code prints. It stops a check that prints far too much (a loop that never ends).
class Screen : public std::streambuf {
public:
    std::string text;

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) return traits_type::not_eof(ch);
        if (text.size() >= kMaxOutput) throw TooMuchOutput();
        text.push_back(traits_type::to_char_type(ch));
        return ch;
    }
    std::streamsize xsputn(const char* s, std::streamsize n) override {
        if (text.size() + static_cast<std::size_t>(n) > kMaxOutput) throw TooMuchOutput();
        text.append(s, static_cast<std::size_t>(n));
        return n;
    }
};

// Keys hands your code one typed line at a time, like a person pressing Enter, and shows each line on the
// screen when your code reads it. After the last line it says "end of input", the way Ctrl+Z or Ctrl+D does.
class Keys : public std::streambuf {
public:
    Keys(std::vector<std::string> lines, Screen* echo) : lines_(std::move(lines)), echo_(echo) {}

protected:
    int_type underflow() override {
        if (gptr() < egptr()) return traits_type::to_int_type(*gptr());
        if (next_ >= lines_.size()) {
            if (++reads_after_end_ > 200) throw TypingUsedUp();
            return traits_type::eof();
        }
        line_ = lines_[next_++] + "\n";
        if (echo_) echo_->text += line_;
        setg(&line_[0], &line_[0], &line_[0] + line_.size());
        return traits_type::to_int_type(*gptr());
    }

private:
    std::vector<std::string> lines_;
    Screen* echo_;
    std::size_t next_ = 0;
    int reads_after_end_ = 0;
    std::string line_;
};

// A session: in is the keyboard (the lines you give), out is the screen. screen() is everything shown,
// typed lines included, as a terminal would show it.
struct Session {
    Screen shown;
    Keys keys;
    std::istream in;
    std::ostream out;
    explicit Session(std::vector<std::string> typed = {})
        : keys(std::move(typed), &shown), in(&keys), out(&shown) {
        in.exceptions(std::ios::badbit);
        out.exceptions(std::ios::badbit);
    }
    const std::string& screen() const { return shown.text; }
};

// Stands in for std::cin during a check: the checks type through the in stream your functions receive.
class NoKeyboard : public std::streambuf {
protected:
    int_type underflow() override { throw ReadKeyboard(); }
};

// ---------------------------------------------------------------- the list of checks
struct Check {
    std::string name;
    void (*fn)();
};

std::vector<Check>& all_checks() {
    static std::vector<Check> list;
    return list;
}

bool add(const char* name, void (*fn)()) {
    all_checks().push_back({name, fn});
    return true;
}

#define KIT_JOIN2(a, b) a##b
#define KIT_JOIN(a, b) KIT_JOIN2(a, b)
#define CHECK(name)                                                                                    \
    static void KIT_JOIN(kit_check_, __LINE__)();                                                     \
    [[maybe_unused]] static const bool KIT_JOIN(kit_added_, __LINE__) =                               \
        add(name, KIT_JOIN(kit_check_, __LINE__));                                                     \
    static void KIT_JOIN(kit_check_, __LINE__)()

// ---------------------------------------------------------------- the checks for this task
// A small contacts file: no email or address for Kabir, quotes and commas in two addresses.
const char* const kSmall =
    "name,phone,email,address\n"
    "Meera Nair,9000000101,meera.nair@example.com,\"Flat 4, Lotus Apartments, Kakkanad, Kochi 682030\"\n"
    "Kabir Mehta,9000000102,,\n"
    "zoya khan,9000000103,zoya.khan@example.org,\"\"\"Noor Manzil\"\", 3rd Cross, Jayanagar, Bengaluru 560011\"\n";
const std::string kNoor = "\"Noor Manzil\", 3rd Cross, Jayanagar, Bengaluru 560011";
const std::string kFlat = "Flat 4, Lotus Apartments, Kakkanad, Kochi 682030";

Contact person(const std::string& name, const std::string& phone, const std::string& email = "",
               const std::string& address = "") {
    return Contact{name, phone, email, address};
}

std::string outcome_text(const Outcome& o) { return "{" + show(o.ok) + ", " + show(o.text) + "}"; }

std::string as_text(const Contact& c) {
    return "{" + show(c.name) + ", " + show(c.phone) + ", " + show(c.email) + ", " + show(c.address) + "}";
}

std::vector<std::string> names(const ContactBook& book) {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < book.size(); ++i) out.push_back(book.at(i).name);
    return out;
}

// Text line by line, each line after "| ", for a FAIL message.
std::string as_shown(const std::string& text) {
    std::string shown;
    for (const std::string& line : lines_of(text)) shown += "\n| " + line;
    return shown;
}

// The book of kSmall, added one by one: 0 Kabir Mehta, 1 Meera Nair, 2 zoya khan.
ContactBook three() {
    ContactBook book;
    for (const Contact& c : {person("Meera Nair", "9000000101", "meera.nair@example.com", kFlat),
                             person("Kabir Mehta", "9000000102"),
                             person("zoya khan", "9000000103", "zoya.khan@example.org", kNoor)}) {
        Outcome o = book.add(c);
        expect(o.ok, "add(" + show(c.name) + ") gave " + outcome_text(o) + " for a good contact");
    }
    return book;
}

// The message of the std::runtime_error that f throws. A FAIL when it throws nothing.
template <class F>
std::string runtime_error_of(F f, const std::string& what_was_done) {
    try {
        f();
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    throw Failed(what_was_done + " should throw std::runtime_error, but it threw nothing");
}

CHECK("a new ContactBook is empty") {
    ContactBook book;
    expect(book.size() == 0, "a new ContactBook has size() " + show(book.size()) + "; expected 0");
}

CHECK("split_csv splits at commas, keeps commas inside quotes and finds empty fields") {
    const std::pair<const char*, std::vector<std::string>> cases[] = {
        {"Meera Nair,9000000101,meera.nair@example.com,Kochi",
         {"Meera Nair", "9000000101", "meera.nair@example.com", "Kochi"}},
        {"Meera Nair,9000000101,,\"Flat 4, Lotus Apartments, Kochi\"",
         {"Meera Nair", "9000000101", "", "Flat 4, Lotus Apartments, Kochi"}},
        {"a,b,", {"a", "b", ""}},
        {",", {"", ""}},
        {"", {""}}};
    for (const auto& [line, want] : cases) {
        std::vector<std::string> got = split_csv(line);
        expect(got == want, "split_csv(" + show(line) + ") gave " + show(got) + ", expected " + show(want));
    }
}

CHECK("split_csv reads two double quotes as one, and throws when a quote is not closed") {
    const std::pair<const char*, std::vector<std::string>> cases[] = {
        {"\"Kabir \"\"KB\"\" Mehta\",9000000102", {"Kabir \"KB\" Mehta", "9000000102"}},
        {"x,\"\"\"Noor Manzil\"\", 3rd Cross\"", {"x", "\"Noor Manzil\", 3rd Cross"}},
        {"\"\",\"\"", {"", ""}}};
    for (const auto& [line, want] : cases) {
        std::vector<std::string> got = split_csv(line);
        expect(got == want, "split_csv(" + show(line) + ") gave " + show(got) + ", expected " + show(want));
    }
    std::string what = runtime_error_of([] { split_csv("Meera,\"Flat 4, Kochi"); },
                                        "split_csv(" + show("Meera,\"Flat 4, Kochi") + ")");
    expect(what == "a quote is not closed", "for a quote that is never closed, split_csv threw " + show(what) +
                                                ", expected \"a quote is not closed\"");
}

CHECK("csv_field quotes only text with a comma, a double quote or a space at either end") {
    const std::pair<std::string, std::string> cases[] = {
        {"Kochi", "Kochi"},
        {"", ""},
        {"Meera Nair", "Meera Nair"},
        {"meera.nair@example.com", "meera.nair@example.com"},
        {"Flat 4, Lotus", "\"Flat 4, Lotus\""},
        {"Kabir \"KB\" Mehta", "\"Kabir \"\"KB\"\" Mehta\""},
        {"\"Sai Krupa\", 4th Cross", "\"\"\"Sai Krupa\"\", 4th Cross\""},
        {" Kochi", "\" Kochi\""},
        {"Kochi ", "\"Kochi \""}};
    for (const auto& [text, want] : cases) {
        std::string got = csv_field(text);
        expect(got == want, "csv_field(" + show(text) + ") gave " + show(got) + ", expected " + show(want));
    }
}

CHECK("split_csv reads back what csv_field writes") {
    const std::vector<std::string> fields = {"Kabir \"KB\" Mehta", "", "a,b,,c", "\"\"", " both ends ", "\"",
                                             "plain"};
    std::string line;
    for (std::size_t i = 0; i < fields.size(); ++i) line += (i ? "," : "") + csv_field(fields[i]);
    std::vector<std::string> got = split_csv(line);
    expect(got == fields, "csv_field wrote the line " + show(line) + "; split_csv read it as " + show(got) +
                              ", expected " + show(fields));
}

CHECK("problem_with finds nothing wrong with good contacts") {
    for (const Contact& c : {person("Meera Nair", "9000000101", "meera.nair@example.com", kFlat),
                             person("Kabir Mehta", "9000000102"),
                             person("Zoya Khan", "9000000103", "z@mail.example.co.in", kNoor)}) {
        std::string got = problem_with(c);
        expect(got.empty(), "problem_with" + as_text(c) + " gave " + show(got) +
                                "; nothing is wrong with it, so expected \"\"");
    }
}

CHECK("problem_with needs a name and a phone number of exactly 10 digits") {
    const std::pair<Contact, std::string> cases[] = {
        {person("", "9000000101"), "The name is empty."},
        {person("   ", "9000000101"), "The name is empty."},
        {person("", ""), "The name is empty."},
        {person("Meera Nair", ""), "The phone number is empty."},
        {person("Meera Nair", "98765"), "98765 is not a phone number: type 10 digits."},
        {person("Meera Nair", "90000001011"), "90000001011 is not a phone number: type 10 digits."},
        {person("Meera Nair", "90000abcde"), "90000abcde is not a phone number: type 10 digits."}};
    for (const auto& [c, want] : cases) {
        std::string got = problem_with(c);
        expect(got == want, "for the name " + show(c.name) + " and the phone " + show(c.phone) +
                                ", problem_with gave " + show(got) + ", expected " + show(want));
    }
}

CHECK("problem_with turns down email addresses that cannot work") {
    for (const char* email : {"meera.example.com", "meera@example", "@example.com", "meera@@example.com",
                              "meera@x@example.com", "meera nair@example.com", "meera@.com", "meera@example."}) {
        std::string got = problem_with(person("Meera Nair", "9000000101", email));
        std::string want = std::string(email) + " is not an email address.";
        expect(got == want, "for the email " + show(email) + ", problem_with gave " + show(got) + ", expected " +
                                show(want));
    }
}

CHECK("add keeps the book in name order, whatever the capitals") {
    ContactBook book;
    Outcome o;
    for (const Contact& c : {person("Meera Nair", "9000000101"), person("zoya khan", "9000000103"),
                             person("Kabir Mehta", "9000000102"), person("aarav shah", "9000000104")}) {
        o = book.add(c);
        expect(o.ok, "add(" + show(c.name) + ") gave " + outcome_text(o) + " for a good contact");
    }
    expect(o.text == "Added aarav shah.", "the last add gave the message " + show(o.text) +
                                              ", expected \"Added aarav shah.\"");
    std::vector<std::string> want = {"aarav shah", "Kabir Mehta", "Meera Nair", "zoya khan"};
    expect(names(book) == want, "after adding Meera Nair, zoya khan, Kabir Mehta and aarav shah, the book holds " +
                                    show(names(book)) + "; expected " + show(want) + ": compare lower(name)");
}

CHECK("add turns down a contact with a problem, and a phone number already saved") {
    ContactBook book = three();
    Outcome o = book.add(person("Farah Iqbal", "98765"));
    std::string want = "98765 is not a phone number: type 10 digits.";
    expect(!o.ok && o.text == want, "add with the phone 98765 gave " + outcome_text(o) + ", expected {false, " +
                                        show(want) + "}");
    o = book.add(person("Farah Iqbal", "9000000101"));
    want = "9000000101 is already saved for Meera Nair.";
    expect(!o.ok && o.text == want, "add with Meera Nair's phone gave " + outcome_text(o) + ", expected {false, " +
                                        show(want) + "}");
    expect(book.size() == 3, "after two refused adds the book should still hold 3 contacts; it holds " +
                                 show(book.size()));
}

CHECK("update changes a contact, lets it keep its own phone and keeps the name order") {
    ContactBook book = three();
    Outcome o = book.update(0, person("Zubin Mehta", "9000000102", "zubin@example.com"));
    expect(o.ok && o.text == "Saved the changes to Zubin Mehta.",
           "update(0, Zubin Mehta with Kabir Mehta's own phone) gave " + outcome_text(o) +
               ", expected {true, \"Saved the changes to Zubin Mehta.\"}");
    std::vector<std::string> want = {"Meera Nair", "zoya khan", "Zubin Mehta"};
    expect(names(book) == want, "after Kabir Mehta became Zubin Mehta the book holds " + show(names(book)) +
                                    "; expected " + show(want));
    expect(book.at(2).email == "zubin@example.com", "Zubin Mehta's email is " + show(book.at(2).email) +
                                                        "; expected \"zubin@example.com\"");
}

CHECK("update turns down a problem, and another contact's phone number") {
    ContactBook book = three();
    Outcome o = book.update(1, person("Meera Nair", "9000000102"));
    std::string want = "9000000102 is already saved for Kabir Mehta.";
    expect(!o.ok && o.text == want, "update(1, Meera Nair with Kabir Mehta's phone) gave " + outcome_text(o) +
                                        ", expected {false, " + show(want) + "}");
    o = book.update(1, person("Meera Nair", "9000000101", "meera@example"));
    want = "meera@example is not an email address.";
    expect(!o.ok && o.text == want, "update(1, ...) with the email meera@example gave " + outcome_text(o) +
                                        ", expected {false, " + show(want) + "}");
    expect(book.at(1).email == "meera.nair@example.com", "a refused update changed Meera Nair to " +
                                                             as_text(book.at(1)));
}

CHECK("remove deletes the contact at the index and says who it was") {
    ContactBook book = three();
    std::string got = book.remove(1);
    expect(got == "Deleted Meera Nair.", "remove(1) gave " + show(got) + ", expected \"Deleted Meera Nair.\"");
    std::vector<std::string> want = {"Kabir Mehta", "zoya khan"};
    expect(names(book) == want, "after remove(1) the book holds " + show(names(book)) + "; expected " + show(want));
}

CHECK("find matches part of a name in any letters, or digits of a phone number") {
    ContactBook book = three();
    const std::pair<const char*, std::vector<std::size_t>> cases[] = {
        {"nair", {1}},       {"MEHTA", {0}},       {" Zoya ", {2}},       {"a", {0, 1, 2}},
        {"a n", {1}},        {"0102", {0}},        {"900000010", {0, 1, 2}}, {"9000000103", {2}},
        {"", {}},            {"   ", {}},          {"12ab", {}}};
    for (const auto& [text, want] : cases) {
        std::vector<std::size_t> got = book.find(text);
        expect(got == want, "find(" + show(text) + ") gave the indexes " + show(got) + ", expected " + show(want) +
                                " (0 is Kabir Mehta, 1 Meera Nair, 2 zoya khan)");
    }
}

CHECK("load reads every contact, quoted fields included, and replaces what was there") {
    TempFile file("contacts.csv", kSmall);
    ContactBook book;
    Outcome o = book.add(person("Old Contact", "9000000999"));
    expect(o.ok, "add(\"Old Contact\") gave " + outcome_text(o));
    bool loaded = book.load(file.path);
    expect(loaded, "load(" + show(file.path) + ") gave false for a file that is there");
    std::vector<std::string> want = {"Kabir Mehta", "Meera Nair", "zoya khan"};
    expect(names(book) == want, "after load the book holds " + show(names(book)) + "; expected " + show(want) +
                                    " (load starts from an empty book)");
    expect(book.at(0).email.empty() && book.at(0).address.empty(),
           "Kabir Mehta has no email or address in the file, but was read as " + as_text(book.at(0)));
    expect(book.at(1).address == kFlat, "Meera Nair's address was read as " + show(book.at(1).address) +
                                            ", expected " + show(kFlat));
    expect(book.at(2).email == "zoya.khan@example.org" && book.at(2).address == kNoor,
           "zoya khan was read as " + as_text(book.at(2)));
    std::string windows = kSmall;                // the same file with Windows line ends
    for (std::size_t at = windows.find('\n'); at != std::string::npos; at = windows.find('\n', at + 2))
        windows.insert(at, "\r");
    TempFile crlf("crlf.csv", windows);
    expect(book.load(crlf.path) && names(book) == want && book.at(2).address == kNoor,
           "a file with Windows line ends (\\r\\n) was read as " + show(names(book)) + ": trim each field");
}

CHECK("load gives false for a file that is not there, and an empty book") {
    TempFile missing("missing.csv");             // makes sure there is no such file
    ContactBook book = three();
    bool loaded = book.load(missing.path);
    expect(!loaded, "load(" + show(missing.path) + ") gave true, but there is no such file");
    expect(book.size() == 0, "after load of a missing file the book should be empty; it holds " +
                                 show(book.size()) + " contacts");
}

CHECK("load throws std::runtime_error with the file and line it cannot use") {
    const std::pair<std::string, std::string> cases[] = {
        {"name,phone\nMeera Nair,9000000101\n", "line 1: the first line should be name,phone,email,address"},
        {"\n", "line 1: the first line should be name,phone,email,address"},
        {"name,phone,email,address\nMeera Nair,9000000101,,\n\nKabir Mehta,9000000102,\n",
         "line 4: expected 4 fields, found 3"},
        {"name,phone,email,address\nMeera Nair,9000000101,,\"Flat 4, Kochi\n", "line 2: a quote is not closed"},
        {"name,phone,email,address\nMeera Nair,9000000101,,\nKabir Mehta,98765,,\n",
         "line 3: 98765 is not a phone number: type 10 digits."},
        {"name,phone,email,address\nMeera Nair,9000000101,,\nKabir Mehta,9000000101,,\n",
         "line 3: 9000000101 is already saved for Meera Nair."}};
    for (const auto& [text, reason] : cases) {
        TempFile file("contacts.csv", text);
        std::string want = file.path + " " + reason;
        ContactBook book;
        std::string what = runtime_error_of([&book, &file] { book.load(file.path); },
                                            "load of the file" + as_shown(text) + "\n");
        expect(what == want, "for the file" + as_shown(text) + "\nload threw " + show(what) + ", expected " +
                                 show(want));
    }
}

CHECK("save writes the header and one line per contact, and throws if it cannot") {
    TempFile file("saved.csv");
    ContactBook book = three();
    book.save(file.path);
    std::string want = std::string("name,phone,email,address\n") + "Kabir Mehta,9000000102,,\n" +
                       "Meera Nair,9000000101,meera.nair@example.com,\"" + kFlat + "\"\n" +
                       "zoya khan,9000000103,zoya.khan@example.org,\"\"\"Noor Manzil\"\", 3rd Cross, Jayanagar, " +
                       "Bengaluru 560011\"\n";
    std::string got = read_file(file.path);
    expect(got == want, "save wrote" + as_shown(got) + "\nexpected" + as_shown(want));
    std::string path = "check-temp-no-such-folder/contacts.csv";
    std::string what = runtime_error_of([&book, &path] { book.save(path); },
                                        "save(" + show(path) + "), into a folder that is not there,");
    expect(what == "Cannot write " + path, "save threw " + show(what) + ", expected " + show("Cannot write " + path));
}

CHECK("load reads back what save wrote") {
    TempFile file("round.csv");
    ContactBook first;
    for (const Contact& c : {person("Kabir \"KB\" Mehta", "9000000102", "", "12, Station Road, Kaloor, Kochi"),
                             person("Meera Nair", "9000000101", "meera.nair@example.com", kNoor),
                             person("Ravi, Junior", "9000000105", "ravi@example.net", "\"Om Sadan\", Mysuru")}) {
        Outcome o = first.add(c);
        expect(o.ok, "add(" + show(c.name) + ") gave " + outcome_text(o) + " for a good contact");
    }
    first.save(file.path);
    ContactBook second;
    expect(second.load(file.path), "load gave false for the file that save had just written");
    expect(second.size() == first.size(), "save wrote 3 contacts, and load read " + show(second.size()) +
                                              ". The file:" + as_shown(read_file(file.path)));
    for (std::size_t i = 0; i < first.size(); ++i) {
        const Contact& a = first.at(i);
        const Contact& b = second.at(i);
        expect(a.name == b.name && a.phone == b.phone && a.email == b.email && a.address == b.address,
               as_text(a) + " was saved, and read back as " + as_text(b));
    }
}

CHECK("the program: add a contact, then 0 saves it to the file") {
    TempFile file("contacts.csv", kSmall);
    Session s({"3", "Farah Iqbal", "90000 31415", "farah.iqbal@example.org", kNoor, "0"});
    int code = run(s.in, s.out, file.path);
    expect(contains(s.screen(), "Added Farah Iqbal."), "the screen should say \"Added Farah Iqbal.\" It shows:" +
                                                          tail(s.screen(), 8));
    std::string want = "Farah Iqbal,9000031415,farah.iqbal@example.org,\"\"\"Noor Manzil\"\", 3rd Cross, "
                       "Jayanagar, Bengaluru 560011\"\n";
    std::string saved = read_file(file.path);
    expect(contains(saved, want), "after 0 the file should hold the line " + show(want) + " It holds:" +
                                      as_shown(saved));
    std::string goodbye = "Saved 4 contacts to " + file.path + ". Goodbye.";
    expect(code == 0 && contains(s.screen(), goodbye), "the program should end with " + show(goodbye) +
                                                           " and return 0. It returned " + show(code) +
                                                           " and shows:" + tail(s.screen(), 4));
}

CHECK("the program: edit and delete, and the end of the typing saves too") {
    TempFile file("contacts.csv", kSmall);
    Session s({"4", "nair", "", "9000000111", "", "-", "5", "kabir", "y"});
    int code = run(s.in, s.out, file.path);
    std::string saved = read_file(file.path);
    std::string want = "Meera Nair,9000000111,meera.nair@example.com,\n";
    expect(contains(saved, want), "Meera Nair got the phone 9000000111 and no address (-), then the typing ended. "
                                  "The file should hold " + show(want) + " It holds:" + as_shown(saved));
    expect(!contains(saved, "Kabir"), "Kabir Mehta was deleted, but the file still holds him:" + as_shown(saved));
    expect(code == 0, "run() returned " + show(code) + "; expected 0");
}

CHECK("the program will not start, or save over the file, when a line is bad") {
    std::string text = "name,phone,email,address\nMeera Nair,9000000101,,\nKabir Mehta,98765,,\n";
    TempFile file("contacts.csv", text);
    Session s({"0"});
    int code = run(s.in, s.out, file.path);
    std::string want = "Keep in Touch cannot start: " + file.path + " line 3: 98765 is not a phone number: type "
                       "10 digits.";
    expect(contains(s.screen(), want), "the screen should say " + show(want) + " It shows:" + tail(s.screen(), 4));
    expect(code == 1, "run() returned " + show(code) + "; expected 1");
    expect(read_file(file.path) == text, "the file was changed: a program that cannot read a file must not save "
                                         "over it");
}

CHECK("the program starts an empty book when there is no file, and 0 makes the file") {
    TempFile file("new.csv");                    // makes sure there is no such file
    Session s({"0"});
    int code = run(s.in, s.out, file.path);
    expect(contains(s.screen(), "there is no " + file.path + " yet"), "with no file, the screen should say "
                                                                      "there is none yet. It shows:" +
                                                                          tail(s.screen(), 4));
    std::string saved = read_file(file.path);
    expect(code == 0 && saved == "name,phone,email,address\n", "0 should save an empty book: the header line and "
                                                               "nothing more. The file holds:" + as_shown(saved));
}

// ---------------------------------------------------------------- running them
const char* running = nullptr;        // the check that is running now
std::size_t running_no = 0;
bool on_terminal = false;

const char* const kCrashMemory =
    "your code crashed the program: it used memory it does not own. Usual causes: an index past\n"
    "        the end of an array or vector, a pointer to nothing (nullptr), an object already deleted,\n"
    "        or a function that keeps calling itself.";
const char* const kCrashDivide =
    "your code crashed the program: a whole number was divided by zero. Check the number before\n"
    "        you divide with / or %.";
const char* const kCrashStack =
    "your code crashed the program: the stack ran out, which usually means a function keeps calling\n"
    "        itself and never reaches the case that stops it.";
const char* const kCrashAbort =
    "your code stopped the program (abort). Read any message printed just above. Usual causes: * or\n"
    "        .value() on an empty std::optional, an index past the end of a vector, an exception thrown\n"
    "        out of a destructor, or memory deleted twice.";
const char* const kCrashOther = "your code crashed the program.";
const char* const kTooSlow =
    "still running after 10 seconds: look for a loop that never ends. A stream that failed (for\n"
    "        example after letters where a number was expected) and was never cleared is the usual cause.";

void raw_write(const char* text) {    // safe to use while the program is crashing
#if defined(_WIN32)
    int ignored = _write(1, text, static_cast<unsigned>(std::strlen(text)));
#else
    ssize_t ignored = ::write(1, text, std::strlen(text));
#endif
    (void)ignored;
}

[[noreturn]] void stop(const char* why) {
    raw_write(on_terminal ? "\r  FAIL  " : "  FAIL  ");
    raw_write(running ? running : "(between two checks)");
    raw_write("\n        ");
    raw_write(why);
    char line[160];
    std::snprintf(line, sizeof line, "\n\nThe checks stopped at check %u of %u. Fix this one, then build check "
                  "and run it again.\n", static_cast<unsigned>(running_no),
                  static_cast<unsigned>(all_checks().size()));
    raw_write(line);
    std::_Exit(1);
}

extern "C" void kit_on_signal(int sig) {
    if (sig == SIGABRT) stop(kCrashAbort);
    if (sig == SIGFPE) stop(kCrashDivide);
    if (sig == SIGSEGV) stop(kCrashMemory);
#if !defined(_WIN32)
    if (sig == SIGBUS) stop(kCrashMemory);
    if (sig == SIGALRM) stop(kTooSlow);
#endif
    stop(kCrashOther);
}

#if defined(_WIN32)
// Windows reports a crash as an exception code, not a signal. The first field of EXCEPTION_POINTERS
// points to an EXCEPTION_RECORD, whose first field is that code.
}  // namespace kitcheck
struct _EXCEPTION_POINTERS;
typedef long(__stdcall* KitCrashFilter)(struct _EXCEPTION_POINTERS*);
extern "C" __declspec(dllimport) KitCrashFilter __stdcall SetUnhandledExceptionFilter(KitCrashFilter);
namespace kitcheck {

long __stdcall on_crash(struct _EXCEPTION_POINTERS* info) {
    unsigned long code = **reinterpret_cast<unsigned long**>(info);
    if (code == 0xC0000005UL) stop(kCrashMemory);   // access violation
    if (code == 0xC0000094UL) stop(kCrashDivide);   // integer divide by zero
    if (code == 0xC00000FDUL) stop(kCrashStack);    // stack overflow
    stop(kCrashOther);
}

std::atomic<long long> deadline{0};   // milliseconds on the steady clock; 0 while no check runs

long long now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
void watch_for_crashes() {
    SetUnhandledExceptionFilter(on_crash);
    std::signal(SIGABRT, kit_on_signal);
    std::thread([] {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            long long at = deadline.load();
            if (at && now_ms() > at) stop(kTooSlow);
        }
    }).detach();
}
void arm() { deadline = now_ms() + kSeconds * 1000LL; }
void disarm() { deadline = 0; }
#else
void watch_for_crashes() {
    static char spare_stack[1 << 16];     // the crash report needs a stack even when the stack ran out
    stack_t spare;
    std::memset(&spare, 0, sizeof spare);
    spare.ss_sp = spare_stack;
    spare.ss_size = sizeof spare_stack;
    sigaltstack(&spare, nullptr);
    struct sigaction action;
    std::memset(&action, 0, sizeof action);
    action.sa_handler = kit_on_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_ONSTACK;
    for (int sig : {SIGSEGV, SIGBUS, SIGFPE, SIGABRT, SIGALRM}) sigaction(sig, &action, nullptr);
}
void arm() { alarm(kSeconds); }
void disarm() { alarm(0); }
#endif

std::string kind_of(const std::exception& e) {
    if (dynamic_cast<const std::invalid_argument*>(&e)) return "std::invalid_argument";
    if (dynamic_cast<const std::out_of_range*>(&e)) return "std::out_of_range";
    if (dynamic_cast<const std::length_error*>(&e)) return "std::length_error";
    if (dynamic_cast<const std::domain_error*>(&e)) return "std::domain_error";
    if (dynamic_cast<const std::logic_error*>(&e)) return "std::logic_error";
    if (dynamic_cast<const std::overflow_error*>(&e)) return "std::overflow_error";
    if (dynamic_cast<const std::range_error*>(&e)) return "std::range_error";
    if (dynamic_cast<const std::ios_base::failure*>(&e)) return "std::ios_base::failure";
    if (dynamic_cast<const std::runtime_error*>(&e)) return "std::runtime_error";
    if (dynamic_cast<const std::bad_alloc*>(&e)) return "std::bad_alloc";
    if (dynamic_cast<const std::bad_cast*>(&e)) return "std::bad_cast";
    return "an exception";
}

std::string explain_current() {
    try {
        throw;
    } catch (const Failed& e) {
        return e.what();
    } catch (const TooMuchOutput&) {
        return "your code printed more than 200,000 characters, so a loop probably never ends. A stream that "
               "failed (for example after letters where a number was expected) and was never cleared is the "
               "usual cause.";
    } catch (const TypingUsedUp&) {
        return "your code kept reading after the typing ran out. When reading fails at the end of input, leave "
               "the loop.";
    } catch (const ReadKeyboard&) {
        return "your code read from std::cin. Read from the in stream your function receives, so the checks "
               "(and anything else) can type into it.";
    } catch (const std::logic_error& e) {
        std::string what = e.what();
        if (what.rfind("TODO ", 0) == 0) return "not written yet: " + what;
        return "your code threw " + kind_of(e) + ": " + what;
    } catch (const std::bad_optional_access&) {
        return "your code threw std::bad_optional_access: it used .value() on an empty std::optional.";
    } catch (const std::exception& e) {
        return "your code threw " + kind_of(e) + ": " + e.what();
    } catch (...) {
        return "your code threw something that is not a std::exception.";
    }
}

// Lines of at most 92 characters, so the report fits a terminal 100 characters wide. Lines that start
// with "| " show your program's screen and stay as they are.
std::string wrap(const std::string& text, std::size_t width = 92) {
    std::string out;
    for (const std::string& line : lines_of(text)) {
        if (!out.empty()) out += "\n";
        if (line.rfind("| ", 0) == 0 || line.size() <= width) {
            out += line;
            continue;
        }
        std::string rest = line;
        while (rest.size() > width) {
            std::size_t cut = rest.rfind(' ', width);
            if (cut == std::string::npos || cut == 0) cut = width;
            out += rest.substr(0, cut) + "\n";
            rest = rest.substr(rest[cut] == ' ' ? cut + 1 : cut);
        }
        out += rest;
    }
    return out;
}

void say(const std::string& text) {
    std::fputs(text.c_str(), stdout);
    std::fflush(stdout);
}

int run_all() {
#if defined(_WIN32)
    on_terminal = _isatty(_fileno(stdout)) != 0;
#else
    on_terminal = isatty(fileno(stdout)) != 0;
#endif
    watch_for_crashes();
    std::streambuf* real_cout = std::cout.rdbuf();
    std::streambuf* real_cerr = std::cerr.rdbuf();
    std::streambuf* real_clog = std::clog.rdbuf();
    std::streambuf* real_cin = std::cin.rdbuf();

    say("Checking your code\n\n");
    std::size_t passed = 0;
    for (const Check& c : all_checks()) {
        running = c.name.c_str();
        ++running_no;
        if (on_terminal) say("  ....  " + c.name);
        Screen stray;
        NoKeyboard no_keys;
        std::cout.rdbuf(&stray);
        std::cerr.rdbuf(&stray);
        std::clog.rdbuf(&stray);
        std::cin.rdbuf(&no_keys);
        std::cin.exceptions(std::ios::badbit);
        std::string problem;
        arm();
        try {
            c.fn();
        } catch (...) {
            problem = explain_current();
            if (problem.empty()) problem = "failed";
        }
        disarm();
        std::cout.rdbuf(real_cout);
        std::cerr.rdbuf(real_cerr);
        std::clog.rdbuf(real_clog);
        std::cin.rdbuf(real_cin);
        std::cin.exceptions(std::ios::goodbit);
        std::cin.clear();
        if (!problem.empty() && !stray.text.empty() && problem.rfind("not written yet", 0) != 0)
            problem += "\n(Your code also printed to std::cout. Print to the out stream your function receives.)";
        std::string line = (on_terminal ? "\r" : "") + std::string(problem.empty() ? "  PASS  " : "  FAIL  ") + c.name;
        if (!problem.empty()) {
            for (const std::string& part : lines_of(wrap(problem))) line += "\n        " + part;
        } else {
            ++passed;
        }
        say(line + "\n");
    }
    running = nullptr;
    say("\n" + std::to_string(passed) + " of " + std::to_string(all_checks().size()) + " checks passed.\n");
    if (passed == all_checks().size())
        say("Your code does everything the checker tests. Now work through the test plan in the guide.\n");
    std::fflush(nullptr);
    std::_Exit(passed == all_checks().size() ? 0 : 1);
}

}  // namespace kitcheck

int main() { return kitcheck::run_all(); }

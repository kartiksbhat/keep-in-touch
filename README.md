# Keep in Touch

A contact book for the command line, in C++: contacts in a std::vector kept in name order, search by name or phone, add, edit and delete, and a CSV file read at the start and written at the end.

**Built for:** Workora C++ Programming, Task 5 (Contact Management System)

![The program running in a terminal](screenshot.png)

## What it does

- Reads data/contacts.csv at the start and writes it back at the end, so nothing is lost between runs
- Finds contacts by part of a name, in any capitals, or by digits of a phone number
- Adds, edits and deletes contacts; a phone number belongs to one contact only
- Checks every contact: a name, a phone number of 10 digits and an email address that can work
- Reads and writes proper CSV, so addresses may hold commas and double quotes
- Will not start, or save over the file, when a line in it is broken

## Build and run it

You need a C++17 compiler: g++ 9 or newer, clang 10 or newer, or Visual Studio 2019 or newer.

1. Build it: `g++ -std=c++17 -Wall -o keep-in-touch main.cpp contacts.cpp menu.cpp`
2. Run it: `./keep-in-touch`. It reads data/contacts.csv, shows the menu and saves the file again when you choose 0.
3. To start again with the 150 made-up contacts, copy data/contacts.csv from a fresh unzip of the kit.

## How I checked it

- `g++ -std=c++17 -Wall -o check check.cpp contacts.cpp menu.cpp`, then `./check`, runs the checks that came with the task.
- All 23 of 23 automated checks pass (`screenshot-checks.png`).
- Tested manually in PowerShell with `.\keep-in-touch`: case-insensitive name search (`meera` / `MEERA`), digit-based phone search (`9000`), adding a contact with commas and quotes in the address, rejecting invalid/duplicate phone numbers, editing fields (`Enter` to keep, `-` to clear), and verifying that a malformed line in `data/contacts.csv` stops startup without overwriting the file.

![Automated checker passing 23 of 23 checks](screenshot-checks.png)

## What this project taught me

Implementing RFC 4180 CSV parsing and escaping from scratch showed how to handle state cleanly with a single boolean flag for quoted fields and doubled double-quotes. Keeping `contacts_` encapsulated in `ContactBook` ensured every modification goes through validation and case-insensitive sorting via `std::sort` and a lambda. Throwing `std::runtime_error` with exact file and line numbers also made file-loading errors clear and prevented overwriting corrupted data.
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <ctime>
#include <algorithm>
#include <functional>
#include <stdexcept>

using namespace std;


const string CLIENTS_FILE      = "clients.dat";
const string TRANSACTIONS_FILE = "transactions.log";
const string USERS_FILE        = "users.dat";
const int    MAX_LOGIN_ATTEMPTS = 3;


size_t hashPassword(const string& password) {
    size_t hash = 5381;
    for (char c : password)
        hash = ((hash << 5) + hash) + static_cast<size_t>(c);
    return hash;
}

string currentTimestamp() {
    time_t now = time(nullptr);
    char buf[20];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&now));
    return string(buf);
}

string centsToString(long long cents) {
    long long dollars = cents / 100;
    long long rem     = cents % 100;
    ostringstream oss;
    oss << dollars << "." << setw(2) << setfill('0') << rem;
    return oss.str();
}

long long stringToCents(const string& s) {
    
    size_t dot = s.find('.');
    long long dollars = 0, cents = 0;
    if (dot == string::npos) {
        dollars = stoll(s);
    } else {
        dollars = stoll(s.substr(0, dot));
        string frac = s.substr(dot + 1);
        if (frac.size() == 1) frac += "0";
        if (frac.size() > 2)  frac  = frac.substr(0, 2);
        cents = stoll(frac);
    }
    return dollars * 100 + cents;
}


string readLine(const string& prompt) {
    string line;
    while (true) {
        cout << prompt;
        if (!getline(cin, line)) throw runtime_error("Input stream closed.");
        
        size_t s = line.find_first_not_of(" \t\r\n");
        size_t e = line.find_last_not_of(" \t\r\n");
        line = (s == string::npos) ? "" : line.substr(s, e - s + 1);
        if (!line.empty()) return line;
        cout << "  Input cannot be empty. Try again.\n";
    }
}


long long readAmount(const string& prompt) {
    while (true) {
        cout << prompt;
        string raw;
        if (!getline(cin, raw)) throw runtime_error("Input stream closed.");
        
        bool valid = !raw.empty();
        int dots = 0;
        for (size_t i = 0; i < raw.size() && valid; ++i) {
            if (raw[i] == '.') { ++dots; if (dots > 1) valid = false; }
            else if (!isdigit(raw[i])) valid = false;
        }
        if (valid && dots == 1) {
            size_t dot = raw.find('.');
            if (raw.size() - dot - 1 > 2) valid = false;
        }
        if (!valid || raw == "." ) {
            cout << "  Invalid amount. Enter a positive number (e.g. 100 or 50.25).\n";
            continue;
        }
        long long cents = stringToCents(raw);
        if (cents <= 0) {
            cout << "  Amount must be greater than zero.\n";
            continue;
        }
        return cents;
    }
}


int readChoice(int lo, int hi) {
    while (true) {
        string raw;
        if (!getline(cin, raw)) throw runtime_error("Input stream closed.");
        bool ok = !raw.empty();
        for (char c : raw) if (!isdigit(c)) { ok = false; break; }
        if (ok) {
            int v = stoi(raw);
            if (v >= lo && v <= hi) return v;
        }
        cout << "  Please enter a number between " << lo << " and " << hi << ": ";
    }
}

struct Transaction {
    string    timestamp;
    string    accountNumber;
    string    type;       
    long long amountCents;
    long long balanceCents;
};

class BankAccount {
private:
    string    accountNumber;
    string    accountHolderName;
    long long balanceCents;   

public:
    BankAccount() : balanceCents(0) {}
    BankAccount(const string& num, const string& name, long long cents)
        : accountNumber(num), accountHolderName(name), balanceCents(cents) {}

    
    bool deposit(long long cents) {
        if (cents <= 0) { cout << "  Amount must be greater than zero.\n"; return false; }
        balanceCents += cents;
        return true;
    }

    bool withdraw(long long cents) {
        if (cents <= 0) { cout << "  Amount must be greater than zero.\n"; return false; }
        if (cents > balanceCents) { cout << "  Insufficient funds.\n"; return false; }
        balanceCents -= cents;
        return true;
    }

    string    getAccountNumber()     const { return accountNumber; }
    string    getAccountHolderName() const { return accountHolderName; }
    long long getBalanceCents()      const { return balanceCents; }

    void setAccountNumber(const string& n)  { accountNumber = n; }
    void setAccountHolderName(const string& n) { accountHolderName = n; }
    void setBalanceCents(long long c)        { balanceCents = c; }
};

class AuthManager {
private:
    map<string, size_t> users;   
    string currentUser;

    void load() {
        ifstream f(USERS_FILE);
        if (!f.is_open()) return;
        string user;
        size_t hash;
        while (f >> user >> hash)
            users[user] = hash;
    }

    void save() const {
        ofstream f(USERS_FILE, ios::trunc);
        for (auto& kv : users)
            f << kv.first << " " << kv.second << "\n";
    }

public:
    AuthManager() { load(); }

    bool hasUsers() const { return !users.empty(); }

    void registerUser(const string& username, const string& pin) {
        users[username] = hashPassword(pin);
        save();
    }

    bool login() {
        cout << "\n=== Bank Login ===\n";
        int attempts = 0;
        while (attempts < MAX_LOGIN_ATTEMPTS) {
            string user, pin;
            cout << "Username: ";
            getline(cin, user);
            cout << "PIN     : ";
            getline(cin, pin);

            auto it = users.find(user);
            if (it != users.end() && it->second == hashPassword(pin)) {
                currentUser = user;
                cout << "  Login successful. Welcome, " << user << "!\n";
                return true;
            }
            ++attempts;
            int left = MAX_LOGIN_ATTEMPTS - attempts;
            if (left > 0)
                cout << "  Invalid credentials. " << left << " attempt(s) remaining.\n";
        }
        cout << "  Too many failed attempts. Access denied.\n";
        return false;
    }

    void logout() {
        cout << "  Logged out: " << currentUser << "\n";
        currentUser.clear();
    }

    string getCurrentUser() const { return currentUser; }
};

class TransactionLogger {
public:
    static void record(const Transaction& tx) {
        ofstream f(TRANSACTIONS_FILE, ios::app);
        if (!f.is_open()) return;
        f << tx.timestamp      << "|"
          << tx.accountNumber  << "|"
          << tx.type           << "|"
          << tx.amountCents    << "|"
          << tx.balanceCents   << "\n";
    }

    static vector<Transaction> loadForAccount(const string& accNum) {
        vector<Transaction> result;
        ifstream f(TRANSACTIONS_FILE);
        if (!f.is_open()) return result;
        string line;
        while (getline(f, line)) {
            istringstream ss(line);
            Transaction tx;
            string amt, bal;
            getline(ss, tx.timestamp,     '|');
            getline(ss, tx.accountNumber, '|');
            getline(ss, tx.type,          '|');
            getline(ss, amt,              '|');
            getline(ss, bal,              '|');
            if (tx.accountNumber == accNum) {
                tx.amountCents  = stoll(amt);
                tx.balanceCents = stoll(bal);
                result.push_back(tx);
            }
        }
        return result;
    }
};

class Bank {
private:
    map<string, BankAccount> accounts;
    AuthManager              auth;

    
    void loadAccounts() {
        ifstream f(CLIENTS_FILE);
        if (!f.is_open()) return;
        string line, num, name, bal;
        while (getline(f, num) && getline(f, name) && getline(f, bal)) {
            if (num.empty()) continue;
            long long cents = stoll(bal);
            accounts[num] = BankAccount(num, name, cents);
        }
    }

    void saveAccounts() const {
        ofstream f(CLIENTS_FILE, ios::trunc);
        if (!f.is_open()) { cout << "  ERROR: Cannot write accounts file.\n"; return; }
        for (auto& kv : accounts) {
            auto& a = kv.second;
            f << a.getAccountNumber()     << "\n"
              << a.getAccountHolderName() << "\n"
              << a.getBalanceCents()      << "\n";
        }
    }

    void logTx(const string& accNum, const string& type,
                long long amountCents, long long balanceCents) {
        Transaction tx{ currentTimestamp(), accNum, type, amountCents, balanceCents };
        TransactionLogger::record(tx);
    }

    bool accountExists(const string& num) const {
        return accounts.count(num) > 0;
    }

    
    bool validAccountNumber(const string& s) const {
        if (s.size() < 4 || s.size() > 16) return false;
        for (char c : s) if (!isalnum(c)) return false;
        return true;
    }

    void createAccount() {
        cout << "\n-- Create Account --\n";
        string num = readLine("  Account number (4-16 alphanumeric): ");
        if (!validAccountNumber(num)) {
            cout << "  Invalid account number format.\n"; return;
        }
        if (accountExists(num)) {
            cout << "  Account already exists.\n"; return;
        }

        string name = readLine("  Account holder name: ");
        long long initial = readAmount("  Initial deposit (or 0): ");

        accounts[num] = BankAccount(num, name, initial);
        saveAccounts();
        logTx(num, "CREATE", initial, initial);
        cout << "  Account " << num << " created. Balance: $" << centsToString(initial) << "\n";
    }

    void depositToAccount() {
        cout << "\n-- Deposit --\n";
        string num = readLine("  Account number: ");
        auto it = accounts.find(num);
        if (it == accounts.end()) { cout << "  Account not found.\n"; return; }

        long long amt = readAmount("  Deposit amount: $");
        if (it->second.deposit(amt)) {
            saveAccounts();
            logTx(num, "DEPOSIT", amt, it->second.getBalanceCents());
            cout << "  New balance: $" << centsToString(it->second.getBalanceCents()) << "\n";
        }
    }

    void withdrawFromAccount() {
        cout << "\n-- Withdraw --\n";
        string num = readLine("  Account number: ");
        auto it = accounts.find(num);
        if (it == accounts.end()) { cout << "  Account not found.\n"; return; }

        long long amt = readAmount("  Withdrawal amount: $");
        if (it->second.withdraw(amt)) {
            saveAccounts();
            logTx(num, "WITHDRAW", amt, it->second.getBalanceCents());
            cout << "  New balance: $" << centsToString(it->second.getBalanceCents()) << "\n";
        }
    }

    void transferBetweenAccounts() {
        cout << "\n-- Transfer --\n";
        string src = readLine("  Source account number: ");
        string dst = readLine("  Destination account number: ");
        if (src == dst)          { cout << "  Cannot transfer to the same account.\n"; return; }
        auto si = accounts.find(src);
        auto di = accounts.find(dst);
        if (si == accounts.end()) { cout << "  Source account not found.\n";      return; }
        if (di == accounts.end()) { cout << "  Destination account not found.\n"; return; }

        long long amt = readAmount("  Transfer amount: $");
        if (si->second.withdraw(amt)) {
            di->second.deposit(amt);
            saveAccounts();
            logTx(src, "TRANSFER_OUT", amt, si->second.getBalanceCents());
            logTx(dst, "TRANSFER_IN",  amt, di->second.getBalanceCents());
            cout << "  Transferred $" << centsToString(amt)
                 << " from " << src << " to " << dst << ".\n";
        }
    }

    void showAccount() const {
        cout << "\n-- Account Details --\n";
        string num = readLine("  Account number: ");
        auto it = accounts.find(num);
        if (it == accounts.end()) { cout << "  Account not found.\n"; return; }

        auto& a = it->second;
        cout << "\n"
             << "  Account Number : " << a.getAccountNumber()     << "\n"
             << "  Holder Name    : " << a.getAccountHolderName() << "\n"
             << "  Balance        : $" << centsToString(a.getBalanceCents()) << "\n";
    }

    void showTransactionHistory() const {
        cout << "\n-- Transaction History --\n";
        string num = readLine("  Account number: ");
        if (!accountExists(num)) { cout << "  Account not found.\n"; return; }

        auto txs = TransactionLogger::loadForAccount(num);
        if (txs.empty()) { cout << "  No transactions found.\n"; return; }

        cout << "\n"
             << left
             << setw(20) << "Timestamp"
             << setw(14) << "Type"
             << setw(12) << "Amount"
             << setw(12) << "Balance" << "\n"
             << string(58, '-') << "\n";

        for (auto& tx : txs) {
            cout << setw(20) << tx.timestamp
                 << setw(14) << tx.type
                 << setw(12) << ("$" + centsToString(tx.amountCents))
                 << setw(12) << ("$" + centsToString(tx.balanceCents))
                 << "\n";
        }
    }

    void listAllAccounts() const {
        cout << "\n-- All Accounts --\n";
        if (accounts.empty()) { cout << "  No accounts on file.\n"; return; }

        cout << "\n"
             << left
             << setw(18) << "Account Number"
             << setw(30) << "Holder Name"
             << setw(14) << "Balance" << "\n"
             << string(62, '-') << "\n";

        for (auto& kv : accounts) {
            auto& a = kv.second;
            cout << setw(18) << a.getAccountNumber()
                 << setw(30) << a.getAccountHolderName()
                 << setw(14) << ("$" + centsToString(a.getBalanceCents()))
                 << "\n";
        }
    }

    void deleteAccount() {
        cout << "\n-- Delete Account --\n";
        string num = readLine("  Account number to delete: ");
        auto it = accounts.find(num);
        if (it == accounts.end()) { cout << "  Account not found.\n"; return; }

        long long bal = it->second.getBalanceCents();
        if (bal > 0) {
            cout << "  Warning: account still has $" << centsToString(bal)
                 << ". Type YES to confirm deletion: ";
            string confirm;
            getline(cin, confirm);
            if (confirm != "YES") { cout << "  Deletion cancelled.\n"; return; }
        }

        logTx(num, "DELETE", 0, 0);
        accounts.erase(it);
        saveAccounts();
        cout << "  Account " << num << " deleted.\n";
    }

    void updateAccountName() {
        cout << "\n-- Update Holder Name --\n";
        string num = readLine("  Account number: ");
        auto it = accounts.find(num);
        if (it == accounts.end()) { cout << "  Account not found.\n"; return; }

        string newName = readLine("  New holder name: ");
        it->second.setAccountHolderName(newName);
        saveAccounts();
        cout << "  Holder name updated.\n";
    }

    
    void printMenu() const {
        cout << "\n╔══════════════════════════════════╗\n"
             << "║      Bank Management System      ║\n"
             << "╠══════════════════════════════════╣\n"
             << "║  1. Create account               ║\n"
             << "║  2. Deposit                      ║\n"
             << "║  3. Withdraw                     ║\n"
             << "║  4. Transfer between accounts    ║\n"
             << "║  5. View account details         ║\n"
             << "║  6. Transaction history          ║\n"
             << "║  7. List all accounts            ║\n"
             << "║  8. Update holder name           ║\n"
             << "║  9. Delete account               ║\n"
             << "║  0. Logout & exit                ║\n"
             << "╚══════════════════════════════════╝\n"
             << "  Choice: ";
    }

public:
    Bank() { loadAccounts(); }
    ~Bank() { saveAccounts(); }

    void run() {
        
        if (!auth.hasUsers()) {
            cout << "\n  First run detected. Create an admin account.\n";
            string user = readLine("  Choose a username: ");
            string pin  = readLine("  Choose a PIN    : ");
            auth.registerUser(user, pin);
            cout << "  Admin account created.\n";
        }

        if (!auth.login()) return;   

        while (true) {
            printMenu();
            int choice = readChoice(0, 9);
            switch (choice) {
                case 1: createAccount();         break;
                case 2: depositToAccount();      break;
                case 3: withdrawFromAccount();   break;
                case 4: transferBetweenAccounts(); break;
                case 5: showAccount();           break;
                case 6: showTransactionHistory(); break;
                case 7: listAllAccounts();       break;
                case 8: updateAccountName();     break;
                case 9: deleteAccount();         break;
                case 0:
                    auth.logout();
                    cout << "  Goodbye.\n";
                    return;
            }
        }
    }
};

int main() {
    try {
        Bank bank;
        bank.run();
    } catch (const exception& e) {
        cerr << "\nFatal error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
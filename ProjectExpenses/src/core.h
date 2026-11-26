#pragma once
#include <cstdint>
#include <string>
#include <vector>
struct sqlite3;
namespace expenses {
using Money = std::int64_t;
Money parseMoney(const std::string& text, bool positive);
std::string formatMoney(Money value);
bool validDate(const std::string& iso);
std::string csvField(const std::string& text, bool protectFormula = true);
struct Project { std::int64_t id; std::string name; Money budget; };
struct Expense { std::int64_t id; std::string date, category, description; Money amount; };
struct Totals { Money spent, remaining; };
class Database {
public:
  explicit Database(const std::string& path);
  ~Database();
  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;
  std::vector<Project> projects() const;
  Project project(std::int64_t id) const;
  std::vector<Expense> list(std::int64_t projectId) const;
  Totals totals(std::int64_t projectId) const;
  std::int64_t createProject(const std::string& name, Money budget);
  void addExpense(std::int64_t projectId, const std::string& date,
                  const std::string& category, const std::string& description, Money amount);
  void removeExpense(std::int64_t projectId, std::int64_t expenseId);
  std::string csv(std::int64_t projectId) const;
private:
  sqlite3* db_ = nullptr;
};
}

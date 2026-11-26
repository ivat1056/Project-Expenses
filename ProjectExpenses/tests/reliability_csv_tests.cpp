#include "core.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <sqlite3.h>
#include <stdexcept>
using namespace expenses;
int checks = 0;
void check(bool ok, const char* message)
{
	++checks;
	if (!ok)
		throw std::runtime_error(message);
}
template <class F> void rejects(F fn, const char* message)
{
	bool failed = false;
	try
	{
		fn();
	}
	catch (const std::exception&)
	{
		failed = true;
	}
	check(failed, message);
}
void execute(const std::string& path, const char* sql)
{
	sqlite3* db = nullptr;
	if (sqlite3_open(path.c_str(), &db) != SQLITE_OK)
		throw std::runtime_error("test db open");
	int rc = sqlite3_exec(db, sql, nullptr, nullptr, nullptr);
	std::string error = sqlite3_errmsg(db);
	sqlite3_close(db);
	if (rc != SQLITE_OK)
		throw std::runtime_error(error);
}
int main()
{
	auto path =
	    (std::filesystem::temp_directory_path() /
	     ("expenses-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db"))
	        .string();
	try
	{
		std::int64_t a, b;
		{
			Database db(path);
			a = db.createProject("Учебный проект", 2000000);
			b = db.createProject("Второй проект", 0);
			db.addExpense(a, "2026-11-25", "Оборудование", "Аренда оборудования", 850000);
			db.addExpense(a, "2026-11-26", "Материалы", "Канцелярские материалы", 400000);
			// Database failure after a trigger already attempted a write: the entire operation must roll back.
			execute(path,
			        "CREATE TRIGGER fail_write BEFORE INSERT ON expenses BEGIN UPDATE projects SET budget_kopecks=0 "
			        "WHERE id=NEW.project_id; SELECT RAISE(FAIL,'simulated storage failure'); END;");
			rejects(
			    [&]
			    {
				    db.addExpense(a, "2026-11-26", "x", "y", 100);
			    },
			    "simulated database failure");
			check(db.project(a).budget == 2000000 && db.list(a).size() == 2,
			      "transaction rolls back earlier trigger write");
			execute(path, "DROP TRIGGER fail_write;");
			check(db.csv(b).find("Аренда") == std::string::npos, "empty project export isolated");
			auto csv = db.csv(a);
			check(csv.rfind("\xEF\xBB\xBF", 0) == 0, "UTF8 BOM");
			check(csv.find("\"8500,00\"") != std::string::npos && csv.find("25.11.2026") != std::string::npos,
			      "CSV money/date format");
			check(csvField("a;\"b\"\nc") == "\"a;\"\"b\"\"\nc\"", "CSV quotes semicolons newline");
			check(csvField("  =1+1") == "\"'  =1+1\"", "Excel formula protection");
			db.addExpense(b, "2026-11-26", "Прочее", "x'); DROP TABLE projects; --", 1);
			check(db.projects().size() == 2 && db.totals(a).spent == 1250000, "SQL injection safe and totals isolated");
			check(db.list(b).size() == 1 && db.list(b).front().description == "x'); DROP TABLE projects; --",
			      "description preserved verbatim");
		}
		std::filesystem::remove(path);
		std::cout << "PASS: " << checks << " checks\n";
		return 0;
	}
	catch (const std::exception& e)
	{
		std::cerr << "FAIL: " << e.what() << "\n";
		std::filesystem::remove(path);
		return 1;
	}
}

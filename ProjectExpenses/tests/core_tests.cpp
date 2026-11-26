#include "core.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <limits>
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
int main()
{
	auto path =
	    (std::filesystem::temp_directory_path() /
	     ("expenses-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".db"))
	        .string();
	try
	{
		check(parseMoney("0,10", true) + parseMoney("0.20", true) == 30, "exact kopecks");
		check(parseMoney("12.3", true) == 1230, "one fractional digit");
		check(parseMoney("0", false) == 0, "zero budget");
		check(parseMoney("92233720368547758,07", true) == std::numeric_limits<Money>::max(), "int64 upper boundary");
		for (auto s : {"", " ", "-1", "0", "abc", "1,234", "1e2", "1.2.3", "1,", "1 00", "+1", "92233720368547758,08"})
			rejects(
			    [&]
			    {
				    parseMoney(s, true);
			    },
			    "invalid expense input");
		rejects(
		    []
		    {
			    parseMoney("-1", false);
		    },
		    "negative budget input");
		check(formatMoney(-150000) == "-1500,00", "negative remainder format");
		check(formatMoney(std::numeric_limits<Money>::min()) == "-92233720368547758,08", "int64 min format");
		check(validDate("2024-02-29") && !validDate("2026-02-29") && !validDate("2026-13-01") &&
		          !validDate("0000-01-01"),
		      "date validation");
		std::int64_t a, b;
		{
			Database db(path);
			a = db.createProject("Учебный проект", 2000000);
			b = db.createProject("Второй проект", 0);
			rejects(
			    [&]
			    {
				    db.createProject("  ", 0);
			    },
			    "blank project name");
			rejects(
			    [&]
			    {
				    db.createProject("Negative", -1);
			    },
			    "negative budget API");
			db.addExpense(a, "2026-11-25", "Оборудование", "Аренда оборудования", 850000);
			db.addExpense(a, "2026-11-26", "Материалы", "Канцелярские материалы", 400000);
			auto totals = db.totals(a);
			check(totals.spent == 1250000 && totals.remaining == 750000, "design example totals");
			check(db.list(b).empty() && db.totals(b).remaining == 0, "project isolation");
			auto expense = db.list(a).front().id;
			rejects(
			    [&]
			    {
				    db.removeExpense(b, expense);
			    },
			    "cross-project deletion rejected");
			check(db.list(a).size() == 2, "cross-project deletion unchanged");
			for (auto bad : {0LL, -1LL})
				rejects(
				    [&]
				    {
					    db.addExpense(a, "2026-11-26", "Материалы", "Item", bad);
				    },
				    "nonpositive expense");
			rejects(
			    [&]
			    {
				    db.addExpense(a, "2026-02-29", "x", "y", 100);
			    },
			    "invalid date rejected by storage");
			rejects(
			    [&]
			    {
				    db.addExpense(a, "2026-11-26", "x", " ", 100);
			    },
			    "blank description");
			rejects(
			    [&]
			    {
				    db.addExpense(99999, "2026-11-26", "x", "y", 100);
			    },
			    "missing project");
			check(db.list(a).size() == 2, "invalid writes unchanged");
			db.addExpense(a, "2026-11-27", "Услуги", "Новый расход", 900000);
			check(db.totals(a).remaining == -150000, "over budget recorded");
			db.removeExpense(a, db.list(a).front().id);
			check(db.totals(a).remaining == 750000, "delete recalculates totals");
			auto max = db.createProject("Boundary", std::numeric_limits<Money>::max());
			db.addExpense(max, "2026-11-26", "x", "limit", std::numeric_limits<Money>::max());
			check(db.totals(max).remaining == 0, "exact budget boundary");
			rejects(
			    [&]
			    {
				    db.addExpense(max, "2026-11-26", "x", "overflow", 1);
			    },
			    "sum overflow rejected");
			check(db.list(max).size() == 1 && db.totals(max).remaining == 0, "overflow write rolled back");
		}
		{
			Database reopened(path);
			check(reopened.projects().size() == 3 && reopened.list(a).size() == 2, "persist across reopen");
			check(reopened.totals(a).remaining == 750000, "totals persist");
		}
		auto backup = path + ".backup";
		std::filesystem::copy_file(path, backup);
		{
			Database restored(backup);
			check(restored.list(a).size() == 2, "closed database backup restores");
		}
		std::filesystem::remove(backup);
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

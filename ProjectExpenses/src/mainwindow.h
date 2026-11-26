#pragma once
#include "core.h"
#include <QMainWindow>
#include <memory>
class QComboBox; class QDateEdit; class QLineEdit; class QPushButton;
class QLabel; class QTableWidget;
class MainWindow final : public QMainWindow {
public:
  explicit MainWindow(const QString& databasePath);
private:
  std::unique_ptr<expenses::Database> db_;
  QString databasePath_;
  QComboBox* projects_; QComboBox* category_; QDateEdit* date_;
  QLineEdit* description_; QLineEdit* amount_;
  QPushButton* create_; QPushButton* add_; QPushButton* remove_; QPushButton* export_;
  QLabel* budget_; QLabel* spent_; QLabel* remaining_; QLabel* warning_; QLabel* status_;
  QTableWidget* table_;
  std::int64_t current_=0;
  void openDatabase();
  void loadProjects(std::int64_t selected=0);
  void loadProject(std::int64_t id);
  void createProject();
  void addExpense();
  void removeExpense();
  void exportCsv();
  void showInstructions();
  void updateActions();
  void error(const QString& message,const std::exception& exception);
};

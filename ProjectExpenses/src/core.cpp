#include "core.h"
#include <sqlite3.h>
#include <algorithm>
#include <cctype>
#include <limits>
#include <stdexcept>

namespace expenses 
{
namespace 
{
std::string trim(const std::string& s) 
{
  auto first=s.find_first_not_of(" \t\r\n");
  if(first==std::string::npos) return {};
  return s.substr(first,s.find_last_not_of(" \t\r\n")-first+1);
}
  [[noreturn]] void fail(sqlite3* db) { throw std::runtime_error(sqlite3_errmsg(db)); 
}
void exec(sqlite3* db,const char* sql) {
  if(sqlite3_exec(db,sql,nullptr,nullptr,nullptr)!=SQLITE_OK) fail(db);
}
class Statement {
  sqlite3* db_; sqlite3_stmt* stmt_=nullptr;
public:
  Statement(sqlite3* db,const char* sql):db_(db) {
    if(sqlite3_prepare_v2(db,sql,-1,&stmt_,nullptr)!=SQLITE_OK) fail(db);
  }
  ~Statement(){sqlite3_finalize(stmt_);}
  void bind(int index,std::int64_t n){if(sqlite3_bind_int64(stmt_,index,n)!=SQLITE_OK) fail(db_);}
  void bind(int index,const std::string& s){
    if(sqlite3_bind_text(stmt_,index,s.c_str(),static_cast<int>(s.size()),SQLITE_TRANSIENT)!=SQLITE_OK) fail(db_);
  }
  bool next(){int rc=sqlite3_step(stmt_);if(rc==SQLITE_ROW)return true;if(rc==SQLITE_DONE)return false;fail(db_);}
  std::int64_t number(int c)const{return sqlite3_column_int64(stmt_,c);}
  std::string text(int c)const{auto p=sqlite3_column_text(stmt_,c);return p?reinterpret_cast<const char*>(p):"";}
};
class Transaction {
  sqlite3* db_; bool committed_=false;
public:
  explicit Transaction(sqlite3* db):db_(db){exec(db_,"BEGIN IMMEDIATE");}
  ~Transaction(){if(!committed_)sqlite3_exec(db_,"ROLLBACK",nullptr,nullptr,nullptr);}
  void commit(){exec(db_,"COMMIT");committed_=true;}
};
void requireText(const std::string& text,const char* message){
  if(trim(text).empty()||text.find('\0')!=std::string::npos)throw std::invalid_argument(message);
}
}
Money parseMoney(const std::string& input,bool positive) 
{
  auto s=trim(input);
  if(s.empty())throw std::invalid_argument("Введите сумму.");
  auto sep=s.find_first_of(",.");
  std::string rub=sep==std::string::npos?s:s.substr(0,sep);
  std::string kop=sep==std::string::npos?"":s.substr(sep+1);
  if(rub.empty()||(sep!=std::string::npos&&(kop.empty()||kop.size()>2)))
    throw std::invalid_argument("Введите сумму с максимум двумя знаками после запятой.");
  auto digits=[](const std::string& a){return std::all_of(a.begin(),a.end(),[](unsigned char c){return c>='0'&&c<='9';});};
  if(!digits(rub)||!digits(kop))throw std::invalid_argument("Сумма должна быть неотрицательным числом, например 1500,50.");
  std::string all=rub+(kop.empty()?"00":kop.size()==1?kop+"0":kop);
  Money result=0;
  for(char c:all)
  {
    int d=c-'0';
    if(result>(std::numeric_limits<Money>::max()-d)/10)
    {
      throw std::invalid_argument("Сумма слишком велика.");
    }
    result=result*10+d;
  }
  if(positive&&result==0)throw std::invalid_argument("Сумма расхода должна быть больше нуля.");
  return result;
}
std::string formatMoney(Money value)
{
  // Avoid negating INT64_MIN.
  std::uint64_t n=value<0?static_cast<std::uint64_t>(-(value+1))+1:static_cast<std::uint64_t>(value);
  auto rub=std::to_string(n/100);auto cents=std::to_string(n%100);
  return (value<0?"-":"")+rub+","+(cents.size()==1?"0":"")+cents;
}
bool validDate(const std::string& s)
{
  if(s.size()!=10||s[4]!='-'||s[7]!='-')return false;
  for(std::size_t i=0;i<s.size();++i)if(i!=4&&i!=7&&(s[i]<'0'||s[i]>'9'))return false;
  int y=std::stoi(s.substr(0,4)),m=std::stoi(s.substr(5,2)),d=std::stoi(s.substr(8,2));
  if(y<1||m<1||m>12)return false;
  int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
  if(y%4==0&&(y%100!=0||y%400==0))days[1]=29;
  return d>=1&&d<=days[m-1];
}
std::string csvField(const std::string& input,bool protectFormula)
{
  auto s=input;auto p=s.find_first_not_of(" \t\r\n");
  if(protectFormula&&p!=std::string::npos&&std::string("=+-@").find(s[p])!=std::string::npos)s="'"+s;
  std::string out="\"";for(char c:s){if(c=='\"')out+='\"';out+=c;}return out+"\"";
}
Database::Database(const std::string& path)
{
  if(sqlite3_open_v2(path.c_str(),&db_,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE,nullptr)!=SQLITE_OK)
  {
    std::string e=db_?sqlite3_errmsg(db_):"Не удалось открыть данные.";
    sqlite3_close(db_);db_=nullptr;throw std::runtime_error(e);
  }
  try
  {
    sqlite3_busy_timeout(db_,3000);
    exec(db_,"PRAGMA foreign_keys=ON; PRAGMA journal_mode=DELETE;");
    Transaction tx(db_);
    exec(db_,"CREATE TABLE IF NOT EXISTS projects(id INTEGER PRIMARY KEY,name TEXT NOT NULL CHECK(length(trim(name))>0),budget_kopecks INTEGER NOT NULL CHECK(typeof(budget_kopecks)='integer' AND budget_kopecks>=0));"
      "CREATE TABLE IF NOT EXISTS expenses(id INTEGER PRIMARY KEY,project_id INTEGER NOT NULL REFERENCES projects(id),date TEXT NOT NULL,category TEXT NOT NULL CHECK(length(trim(category))>0),description TEXT NOT NULL CHECK(length(trim(description))>0),amount_kopecks INTEGER NOT NULL CHECK(typeof(amount_kopecks)='integer' AND amount_kopecks>0));"
      "CREATE INDEX IF NOT EXISTS expenses_project ON expenses(project_id,date,id);");
    tx.commit();
  }
  catch(...){sqlite3_close(db_);db_=nullptr;throw;}
}
Database::~Database(){sqlite3_close(db_);
}
std::vector<Project> Database::projects()const
{
  Statement s(db_,"SELECT id,name,budget_kopecks FROM projects ORDER BY id");std::vector<Project> a;
  while(s.next())a.push_back({s.number(0),s.text(1),s.number(2)});return a;
}
Project Database::project(std::int64_t id)const
{
  Statement s(db_,"SELECT id,name,budget_kopecks FROM projects WHERE id=?");s.bind(1,id);
  if(!s.next())throw std::invalid_argument("Выберите существующий проект.");return {s.number(0),s.text(1),s.number(2)};
}
std::vector<Expense> Database::list(std::int64_t id)const
{
  project(id);Statement s(db_,"SELECT id,date,category,description,amount_kopecks FROM expenses WHERE project_id=? ORDER BY date DESC,id DESC");s.bind(1,id);std::vector<Expense>a;
  while(s.next())a.push_back({s.number(0),s.text(1),s.text(2),s.text(3),s.number(4)});return a;
}
Totals Database::totals(std::int64_t id)const
{
  auto p=project(id);Money spent=0;
  for(const auto& e:list(id))
  {
    if(e.amount<=0||spent>std::numeric_limits<Money>::max()-e.amount)throw std::runtime_error("Общая сумма слишком велика или данные повреждены.");
    spent+=e.amount;
  }
  return {spent,p.budget-spent};
}
std::int64_t Database::createProject(const std::string& name,Money budget)
{
  requireText(name,"Введите название проекта.");if(budget<0)throw std::invalid_argument("Бюджет не может быть отрицательным.");
  Transaction tx(db_);Statement s(db_,"INSERT INTO projects(name,budget_kopecks) VALUES(?,?)");s.bind(1,trim(name));s.bind(2,budget);s.next();auto id=sqlite3_last_insert_rowid(db_);tx.commit();return id;
}
void Database::addExpense(std::int64_t id,const std::string& date,const std::string& cat,const std::string& desc,Money amount){
  if(!validDate(date))throw std::invalid_argument("Укажите корректную дату.");
  requireText(cat,"Выберите категорию.");requireText(desc,"Введите описание расхода.");
  if(amount<=0)throw std::invalid_argument("Сумма расхода должна быть больше нуля.");
  Transaction tx(db_);project(id);Statement s(db_,"INSERT INTO expenses(project_id,date,category,description,amount_kopecks) VALUES(?,?,?,?,?)");
  s.bind(1,id);s.bind(2,date);s.bind(3,trim(cat));s.bind(4,trim(desc));s.bind(5,amount);s.next();
  totals(id); // Overflow is rejected before committing the new row.
  tx.commit();
}
void Database::removeExpense(std::int64_t projectId,std::int64_t expenseId)
{
  Transaction tx(db_);project(projectId);Statement s(db_,"DELETE FROM expenses WHERE id=? AND project_id=?");s.bind(1,expenseId);s.bind(2,projectId);s.next();
  if(sqlite3_changes(db_)!=1)throw std::runtime_error("Запись не найдена в выбранном проекте.");tx.commit();
}
std::string Database::csv(std::int64_t id)const
{
  std::string out="\xEF\xBB\xBF";out+="\"Дата\";\"Категория\";\"Описание\";\"Сумма, ₽\"\r\n";
  for(const auto& e:list(id))
  {
    auto d=e.date.substr(8,2)+"."+e.date.substr(5,2)+"."+e.date.substr(0,4);
    out+=csvField(d,false)+";"+csvField(e.category)+";"+csvField(e.description)+";"+csvField(formatMoney(e.amount),false)+"\r\n";
  }
  return out;
}
}

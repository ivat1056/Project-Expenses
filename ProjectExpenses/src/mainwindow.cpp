#include "mainwindow.h"
#include <QAbstractButton>
#include <QComboBox>
#include <QDateEdit>
#include <QDate>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QSvgRenderer>
#include <QTableWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

namespace
{
std::string utf8(const QString& s)
{
	return s.toUtf8().toStdString();
}
QString text(const std::string& s)
{
	return QString::fromUtf8(s.c_str());
}
QString money(expenses::Money amount)
{
	auto s = text(expenses::formatMoney(amount));
	int stop = s.startsWith('-') ? 1 : 0;
	for (int p = s.indexOf(',') - 3; p > stop; p -= 3)
		s.insert(p, ' ');
	return s + QString::fromUtf8(" ₽");
}
QWidget* field(const QString& title, QWidget* control)
{
	auto w = new QWidget;
	auto l = new QVBoxLayout(w);
	l->setContentsMargins(0, 0, 0, 0);
	l->setSpacing(6);
	l->addWidget(new QLabel(title));
	l->addWidget(control);
	return w;
}
QWidget* total(const QString& title, QLabel*& value)
{
	auto w = new QWidget;
	w->setObjectName("totalCard");
	auto l = new QVBoxLayout(w);
	l->setContentsMargins(14, 10, 14, 12);
	auto label = new QLabel(title);
	label->setObjectName("muted");
	value = new QLabel(QString::fromUtf8("0,00 ₽"));
	value->setObjectName("totalValue");
	l->addWidget(label);
	l->addWidget(value);
	return w;
}
QPushButton* button(const QString& title, bool primary = false)
{
	auto b = new QPushButton(title);
	b->setMinimumHeight(34);
	b->setCursor(Qt::PointingHandCursor);
	if (primary)
		b->setObjectName("primary");
	return b;
}
}
MainWindow::MainWindow(const QString& databasePath) : databasePath_(databasePath)
{
	setWindowTitle(QString::fromUtf8("Расходы проекта"));
	resize(1000, 650);
	setMinimumSize(920, 620);
	setStyleSheet(R"(
	QMainWindow,QDialog
	{
		background:#f6f6f7;
	}
	QWidget
	{
		font-family:"Arial";
		font-size:14px;
		color:#242424;
	}
	QLineEdit,QComboBox,QDateEdit
	{
		background:white;
		border:1px solid #bdbdc3;
		border-radius:2px;
		min-height:32px;
		padding:0 8px;
	}
	QLineEdit:focus,QComboBox:focus,QDateEdit:focus
	{
		border:1px solid #c90033;
	}
	QComboBox
	{
		combobox-popup:0;
	}
	QComboBox QAbstractItemView
	{
		background:white;
		color:#242424;
		border:1px solid #bdbdc3;
		selection-background-color:#fbe7ed;
		selection-color:#242424;
	}
	QLineEdit:disabled,QComboBox:disabled,QDateEdit:disabled
	{
		background:#ededee;
		color:#686870;
	}
	QPushButton
	{
		background:white;
		border:1px solid #bdbdc3;
		border-radius:2px;
		padding:0 16px;
		min-height:32px;
	}
	QPushButton:hover
	{
		background:#f9e5eb;
	}
	QPushButton#primary
	{
		background:#c90033;
		color:white;
		border:1px solid #c90033;
	}
	QPushButton#primary:hover
	{
		background:#ad002c;
	}
	QPushButton:disabled,QPushButton#primary:disabled
	{
		color:#686870;
		background:#ededee;
		border-color:#d9d9dd;
	}
	QWidget#totalCard
	{
		background:white;
		border:1px solid #c9c9cf;
	}
	QLabel#totalValue
	{
		font-size:26px;
		font-weight:600;
	}
	QLabel#muted
	{
		color:#686870;
		font-size:12px;
	}
	QLabel#warning
	{
		color:#c90033;
		font-weight:600;
	}
	QTableWidget
	{
		background:white;
		border:1px solid #d2d2d6;
		gridline-color:#dfdfe3;
		selection-background-color:#fbe7ed;
		selection-color:#242424;
	}
	QHeaderView::section
	{
		background:#e9e9ed;
		border:0;
		border-bottom:1px solid #d2d2d6;
		padding:9px;
		text-align:left;
	}
  )");
	auto central = new QWidget;
	setCentralWidget(central);
	auto root = new QVBoxLayout(central);
	root->setContentsMargins(24, 18, 24, 16);
	root->setSpacing(12);
	auto head = new QHBoxLayout;
	auto logo = new QLabel;
	logo->setFixedSize(258, 31);
	QSvgRenderer svg(QStringLiteral(":/assets/synergy.svg"));
	QPixmap image(516, 62);
	image.fill(Qt::transparent);
	{
		QPainter painter(&image);
		svg.render(&painter);
	}
	image.setDevicePixelRatio(2);
	logo->setPixmap(image);
	auto title = new QLabel(QString::fromUtf8("Расходы проекта"));
	title->setStyleSheet("font-size:24px;font-weight:600;");
	head->addWidget(logo);
	head->addSpacing(10);
	head->addWidget(title);
	head->addStretch();
	root->addLayout(head);
	auto projectRow = new QHBoxLayout;
	projects_ = new QComboBox;
	projects_->setMinimumWidth(300);
	projects_->setAccessibleName(QString::fromUtf8("Проект"));
	create_ = button(QString::fromUtf8("Создать проект"));
	auto instruction = button(QString::fromUtf8("Инструкция"));
	projectRow->addWidget(field(QString::fromUtf8("Проект"), projects_), 1);
	auto projectActions = new QVBoxLayout;
	projectActions->addStretch();
	projectActions->addWidget(create_);
	projectRow->addLayout(projectActions);
	projectRow->addStretch();
	auto helpActions = new QVBoxLayout;
	helpActions->addStretch();
	helpActions->addWidget(instruction);
	projectRow->addLayout(helpActions);
	root->addLayout(projectRow);
	auto totals = new QHBoxLayout;
	totals->setSpacing(16);
	totals->addWidget(total(QString::fromUtf8("Бюджет"), budget_), 1);
	totals->addWidget(total(QString::fromUtf8("Затраты"), spent_), 1);
	totals->addWidget(total(QString::fromUtf8("Остаток"), remaining_), 1);
	root->addLayout(totals);
	warning_ = new QLabel;
	warning_->setObjectName("warning");
	warning_->setWordWrap(true);
	warning_->hide();
	root->addWidget(warning_);
	auto inputs = new QHBoxLayout;
	date_ = new QDateEdit(QDate::currentDate());
	date_->setDisplayFormat("dd.MM.yyyy");
	date_->setCalendarPopup(true);
	date_->setMinimumDate(QDate(1, 1, 1));
	date_->setMaximumDate(QDate(9999, 12, 31));
	category_ = new QComboBox;
	category_->addItems(
	{QString::fromUtf8("Оборудование"), QString::fromUtf8("Материалы"),
	                     QString::fromUtf8("Транспорт"), QString::fromUtf8("Услуги"), QString::fromUtf8("Прочее")});
	description_ = new QLineEdit;
	description_->setMaxLength(1000);
	description_->setPlaceholderText(QString::fromUtf8("Описание расхода"));
	amount_ = new QLineEdit;
	amount_->setMaxLength(24);
	amount_->setPlaceholderText("4000,00");
	inputs->addWidget(field(QString::fromUtf8("Дата"), date_), 2);
	inputs->addWidget(field(QString::fromUtf8("Категория"), category_), 2);
	inputs->addWidget(field(QString::fromUtf8("Описание"), description_), 4);
	inputs->addWidget(field(QString::fromUtf8("Сумма, ₽"), amount_), 2);
	root->addLayout(inputs);
	auto actions = new QHBoxLayout;
	add_ = button(QString::fromUtf8("Добавить расход"), true);
	remove_ = button(QString::fromUtf8("Удалить выбранное"));
	export_ = button(QString::fromUtf8("Экспорт в Excel"));
	actions->addWidget(add_);
	actions->addWidget(remove_);
	actions->addStretch();
	actions->addWidget(export_);
	root->addLayout(actions);
	table_ = new QTableWidget(0, 4);
	table_->setHorizontalHeaderLabels(
	{QString::fromUtf8("Дата"), QString::fromUtf8("Категория"),
	                                   QString::fromUtf8("Описание"), QString::fromUtf8("Сумма, ₽")});
	table_->setSelectionBehavior(QAbstractItemView::SelectRows);
	table_->setSelectionMode(QAbstractItemView::SingleSelection);
	table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
	table_->verticalHeader()->hide();
	table_->verticalHeader()->setDefaultSectionSize(38);
	table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
	table_->setColumnWidth(0, 145);
	table_->setColumnWidth(1, 190);
	table_->setColumnWidth(3, 155);
	table_->setMinimumHeight(120);
	root->addWidget(table_, 1);
	status_ = new QLabel;
	status_->setObjectName("muted");
	root->addWidget(status_);
	connect(instruction, &QPushButton::clicked, this,
	        [this]
	        {
		        showInstructions();
	        });
	connect(create_, &QPushButton::clicked, this,
	        [this]
	        {
		        createProject();
	        });
	connect(add_, &QPushButton::clicked, this,
	        [this]
	        {
		        addExpense();
	        });
	connect(remove_, &QPushButton::clicked, this,
	        [this]
	        {
		        removeExpense();
	        });
	connect(export_, &QPushButton::clicked, this,
	        [this]
	        {
		        exportCsv();
	        });
	connect(table_, &QTableWidget::itemSelectionChanged, this,
	        [this]
	        {
		        updateActions();
	        });
	connect(projects_, qOverload<int>(&QComboBox::currentIndexChanged), this,
	        [this](int index)
	        {
		        if (index < 0)
			        return;
		        auto id = projects_->itemData(index).toLongLong();
		        try
		        {
			        loadProject(id);
		        }
		        catch (const std::exception& e)
		        {
			        QSignalBlocker block(projects_);
			        projects_->setCurrentIndex(projects_->findData(QVariant::fromValue<qlonglong>(current_)));
			        error(QString::fromUtf8("Не удалось открыть выбранный проект."), e);
		        }
	        });
	updateActions();
	QTimer::singleShot(0, this,
	                   [this]
	                   {
		                   openDatabase();
	                   });
}
void MainWindow::openDatabase()
{
	try
	{
		db_ = std::make_unique<expenses::Database>(utf8(databasePath_));
		// The data directory is private to the OS account; enforce it on Unix.
#ifdef Q_OS_UNIX
		QFile::setPermissions(databasePath_, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
		// Do not change permissions on an arbitrary directory selected with --data-file.
#endif
		loadProjects();
	}
	catch (const std::exception& e)
	{
		db_.reset();
		updateActions();
		QMessageBox message(QMessageBox::Critical, QString::fromUtf8("Не удалось открыть данные"),
		                    QString::fromUtf8("Проверьте доступ к папке данных и повторите попытку."),
		                    QMessageBox::Retry | QMessageBox::Close, this);
		message.setDetailedText(databasePath_ + "\n" + text(e.what()));
		if (message.exec() == QMessageBox::Retry)
			QTimer::singleShot(0, this,
			                   [this]
			                   {
				                   openDatabase();
			                   });
	}
}
void MainWindow::loadProjects(std::int64_t selected)
{
	auto data = db_->projects();
	QSignalBlocker block(projects_);
	projects_->clear();
	for (const auto& p : data)
		projects_->addItem(text(p.name), QVariant::fromValue<qlonglong>(p.id));
	if (data.empty())
	{
		current_ = 0;
		table_->setRowCount(0);
		budget_->setText(money(0));
		spent_->setText(money(0));
		remaining_->setText(money(0));
		warning_->hide();
		status_->setText(QString::fromUtf8("Создайте первый проект, чтобы начать работу."));
	}
	else
	{
		int index = projects_->findData(QVariant::fromValue<qlonglong>(selected));
		if (index < 0)
			index = 0;
		projects_->setCurrentIndex(index);
		loadProject(data[static_cast<std::size_t>(index)].id);
	}
	updateActions();
}
void MainWindow::loadProject(std::int64_t id)
{
	// Read everything before replacing the current view, so a read error leaves it intact.
	auto p = db_->project(id);
	auto data = db_->list(id);
	auto totals = db_->totals(id);
	current_ = id;
	table_->setRowCount(0);
	for (const auto& e : data)
	{
		int row = table_->rowCount();
		table_->insertRow(row);
		auto date = QDate::fromString(text(e.date), Qt::ISODate).toString("dd.MM.yyyy");
		QStringList values
		{date, text(e.category), text(e.description), text(expenses::formatMoney(e.amount))};
		for (int c = 0; c < 4; ++c)
		{
			auto item = new QTableWidgetItem(values[c]);
			item->setData(Qt::UserRole, QVariant::fromValue<qlonglong>(e.id));
			if (c == 3)
				item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
			table_->setItem(row, c, item);
		}
	}
	budget_->setText(money(p.budget));
	spent_->setText(money(totals.spent));
	remaining_->setText(money(totals.remaining));
	remaining_->setStyleSheet(totals.remaining < 0 ? "color:#c90033;" : "color:#242424;");
	warning_->setVisible(totals.remaining < 0);
	if (totals.remaining < 0)
		warning_->setText(QString::fromUtf8("Бюджет превышен на ") + money(-totals.remaining));
	status_->setText(QString::fromUtf8("Все изменения сохранены автоматически. Расходов: ") +
	                 QString::number(static_cast<qulonglong>(data.size())));
	updateActions();
}
void MainWindow::updateActions()
{
	bool open = bool(db_);
	bool selected = open && current_ != 0;
	create_->setEnabled(open);
	projects_->setEnabled(open);
	add_->setEnabled(selected);
	export_->setEnabled(selected);
	remove_->setEnabled(selected && table_->currentRow() >= 0);
	for (QWidget* w : QList<QWidget*>
	{date_, category_, description_, amount_})
		w->setEnabled(selected);
}
void MainWindow::error(const QString& message, const std::exception& e)
{
	QMessageBox box(QMessageBox::Critical, QString::fromUtf8("Не удалось сохранить"), message, QMessageBox::Ok, this);
	box.setDetailedText(text(e.what()));
	box.exec();
}
void MainWindow::createProject()
{
	if (!db_)
		return;
	QDialog dialog(this);
	dialog.setWindowTitle(QString::fromUtf8("Создание проекта"));
	dialog.setMinimumWidth(420);
	auto l = new QVBoxLayout(&dialog);
	auto form = new QFormLayout;
	QLineEdit name, budget;
	name.setMaxLength(120);
	budget.setMaxLength(24);
	budget.setText("0,00");
	form->addRow(QString::fromUtf8("Название проекта"), &name);
	form->addRow(QString::fromUtf8("Бюджет, ₽"), &budget);
	l->addLayout(form);
	QDialogButtonBox buttons(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
	buttons.button(QDialogButtonBox::Save)->setText(QString::fromUtf8("Создать"));
	buttons.button(QDialogButtonBox::Save)->setObjectName("primary");
	buttons.button(QDialogButtonBox::Cancel)->setText(QString::fromUtf8("Отмена"));
	l->addWidget(&buttons);
	std::int64_t id = 0;
	connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	connect(&buttons, &QDialogButtonBox::accepted, &dialog,
	        [&]
	        {
		        try
		        {
			        if (name.text().trimmed().isEmpty())
				        throw std::invalid_argument("Введите название проекта.");
			        id = db_->createProject(utf8(name.text().trimmed()),
			                                expenses::parseMoney(utf8(budget.text()), false));
			        dialog.accept();
		        }
		        catch (const std::invalid_argument& e)
		        {
			        QMessageBox::warning(&dialog, QString::fromUtf8("Проверьте данные"), text(e.what()));
		        }
		        catch (const std::exception& e)
		        {
			        error(QString::fromUtf8(
			                  "Не удалось создать проект. Ранее сохранённые данные не изменены. Повторите попытку."),
			              e);
		        }
	        });
	name.setFocus();
	if (dialog.exec() == QDialog::Accepted)
	{
		try
		{
			loadProjects(id);
		}
		catch (const std::exception& e)
		{
			error(QString::fromUtf8("Проект сохранён, но не удалось обновить окно. Перезапустите программу."), e);
		}
	}
}
void MainWindow::addExpense()
{
	if (!db_ || !current_)
		return;
	bool saved = false;
	try
	{
		if (description_->text().trimmed().isEmpty())
			throw std::invalid_argument("Введите описание расхода.");
		if (!date_->hasAcceptableInput())
			throw std::invalid_argument("Укажите корректную дату.");
		auto amount = expenses::parseMoney(utf8(amount_->text()), true);
		db_->addExpense(current_, utf8(date_->date().toString(Qt::ISODate)), utf8(category_->currentText()),
		                utf8(description_->text().trimmed()), amount);
		saved = true;
		loadProject(current_);
		description_->clear();
		amount_->clear();
		description_->setFocus();
		if (db_->totals(current_).remaining < 0)
			QMessageBox::warning(this, QString::fromUtf8("Превышение бюджета"),
			                     warning_->text() +
			                         QString::fromUtf8(".\nРасход сохранён. Проверьте затраты проекта."));
	}
	catch (const std::invalid_argument& e)
	{
		QMessageBox::warning(this, QString::fromUtf8("Проверьте данные"), text(e.what()));
	}
	catch (const std::exception& e)
	{
		error(saved ? QString::fromUtf8("Расход сохранён, но не удалось обновить окно. Перезапустите программу.")
		            : QString::fromUtf8(
		                  "Изменения не сохранены. Ранее сохранённые данные не изменены. Повторите попытку."),
		      e);
	}
}
void MainWindow::removeExpense()
{
	int row = table_->currentRow();
	if (!db_ || !current_ || row < 0)
		return;
	auto item = table_->item(row, 0);
	auto id = item->data(Qt::UserRole).toLongLong();
	auto details = item->text() + " · " + table_->item(row, 1)->text() + "\n" + table_->item(row, 2)->text() + "\n" +
	               table_->item(row, 3)->text() + QString::fromUtf8(" ₽");
	QMessageBox confirm(QMessageBox::Question, QString::fromUtf8("Удаление расхода"),
	                    QString::fromUtf8("Удалить выбранный расход?\n\n") + details,
	                    QMessageBox::Yes | QMessageBox::Cancel, this);
	confirm.button(QMessageBox::Yes)->setText(QString::fromUtf8("Удалить"));
	confirm.button(QMessageBox::Cancel)->setText(QString::fromUtf8("Отмена"));
	confirm.setDefaultButton(QMessageBox::Cancel);
	confirm.setEscapeButton(QMessageBox::Cancel);
	if (confirm.exec() != QMessageBox::Yes)
		return;
	bool saved = false;
	try
	{
		db_->removeExpense(current_, id);
		saved = true;
		loadProject(current_);
	}
	catch (const std::exception& e)
	{
		error(saved ? QString::fromUtf8("Запись удалена, но не удалось обновить окно. Перезапустите программу.")
		            : QString::fromUtf8("Не удалось удалить расход. Ранее сохранённые данные не изменены."),
		      e);
	}
}
void MainWindow::exportCsv()
{
	if (!db_ || !current_)
		return;
	QString path =
	    QFileDialog::getSaveFileName(this, QString::fromUtf8("Экспорт расходов"), QString::fromUtf8("Расходы.csv"),
	                                 "CSV (*.csv)", nullptr, QFileDialog::DontConfirmOverwrite);
	if (path.isEmpty())
		return;
	if (!path.endsWith(".csv", Qt::CaseInsensitive))
		path += ".csv";
	// QFileDialog handles the usual overwrite confirmation; an appended extension may name another existing file.
	if (QFileInfo::exists(path) &&
	    QMessageBox::question(this, QString::fromUtf8("Заменить файл?"),
	                          QString::fromUtf8("Файл уже существует. Заменить его?"),
	                          QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;
	try
	{
		auto bytes = db_->csv(current_);
		QSaveFile file(path);
		if (!file.open(QIODevice::WriteOnly))
			throw std::runtime_error(utf8(file.errorString()));
		if (file.write(bytes.data(), static_cast<qint64>(bytes.size())) != static_cast<qint64>(bytes.size()))
		{
			file.cancelWriting();
			throw std::runtime_error(utf8(file.errorString()));
		}
		if (!file.commit())
			throw std::runtime_error(utf8(file.errorString()));
		QMessageBox::information(this, QString::fromUtf8("Экспорт завершён"),
		                         QString::fromUtf8("Расходы проекта сохранены. Файл можно открыть в Excel.\n\n") +
		                             path);
	}
	catch (const std::exception& e)
	{
		error(QString::fromUtf8("Не удалось экспортировать расходы. Данные проекта не изменены."), e);
	}
}
void MainWindow::showInstructions()
{
	QDialog dialog(this);
	dialog.setWindowTitle(QString::fromUtf8("Инструкция"));
	dialog.resize(650, 430);
	auto l = new QVBoxLayout(&dialog);
	auto label = new QLabel(QString::fromUtf8(
	    "<h3>Работа с расходами</h3>"
	    "1. Создайте проект: укажите название и бюджет. Или выберите существующий проект.<br><br>"
	    "2. Заполните дату, категорию, описание и положительную сумму расхода (например, 4000,50).<br><br>"
	    "3. Нажмите «Добавить расход». Итоги пересчитаются автоматически.<br><br>"
	    "4. Для удаления выберите строку, нажмите «Удалить выбранное» и подтвердите действие.<br><br>"
	    "5. Нажмите «Экспорт в Excel», чтобы сохранить расходы выбранного проекта в CSV.<br><br>"
	    "Все изменения сохраняются автоматически. Интернет не нужен."
	    "<h3>Резервная копия</h3>Откройте папку данных кнопкой ниже, затем закройте программу. "
	    "Скопируйте файл finance.db в безопасное место. Для восстановления при закрытой программе "
	    "сначала сохраните копию текущего файла, затем замените его резервной копией."));
	label->setWordWrap(true);
	label->setTextInteractionFlags(Qt::TextSelectableByMouse);
	l->addWidget(label);
	auto folder = button(QString::fromUtf8("Открыть папку данных"));
	l->addWidget(folder);
	connect(folder, &QPushButton::clicked, &dialog,
	        [this]
	        {
		        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(databasePath_).absolutePath()));
	        });
	QDialogButtonBox buttons(QDialogButtonBox::Close);
	buttons.button(QDialogButtonBox::Close)->setText(QString::fromUtf8("Закрыть"));
	l->addWidget(&buttons);
	connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	dialog.exec();
}

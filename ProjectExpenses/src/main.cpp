#include "mainwindow.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QMessageBox>
#include <QPalette>
#include <QStyle>
int main(int argc, char* argv[])
{
	QApplication app(argc, argv);
	QCoreApplication::setOrganizationName("SynergyStudy");
	QCoreApplication::setApplicationName("ProjectExpenses");
	QCoreApplication::setApplicationVersion("1.0.0");
	app.setStyle("Fusion");
	QPalette palette = app.style()->standardPalette();
	palette.setColor(QPalette::Window, QColor("#f6f6f7"));
	palette.setColor(QPalette::WindowText, QColor("#242424"));
	palette.setColor(QPalette::Base, Qt::white);
	palette.setColor(QPalette::Text, QColor("#242424"));
	palette.setColor(QPalette::Button, Qt::white);
	palette.setColor(QPalette::ButtonText, QColor("#242424"));
	palette.setColor(QPalette::Highlight, QColor("#fbe7ed"));
	palette.setColor(QPalette::HighlightedText, QColor("#242424"));
	palette.setColor(QPalette::PlaceholderText, QColor("#686870"));
	palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#686870"));
	palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#686870"));
	palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#686870"));
	app.setPalette(palette);
	QCommandLineParser parser;
	parser.addHelpOption();
	parser.addVersionOption();
	QCommandLineOption dataFile(
	    QStringList
	    {"data-file"},
	    QString::fromUtf8("Использовать отдельный файл данных (для проверки или переносного запуска)."), "path");
	parser.addOption(dataFile);
	parser.process(app);
	QString path = parser.isSet(dataFile) ? QFileInfo(parser.value(dataFile)).absolutePath()
	                                      : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
	if (path.isEmpty() || !QDir().mkpath(path))
	{
		QMessageBox::critical(
		    nullptr, QString::fromUtf8("Не удалось открыть программу"),
		    QString::fromUtf8("Не удалось создать папку для сохранения данных. Проверьте права доступа."));
		return 1;
	}
	QString databasePath = parser.isSet(dataFile) ? QFileInfo(parser.value(dataFile)).absoluteFilePath()
	                                              : QDir(path).filePath("finance.db");
	MainWindow window(databasePath);
	window.show();
	return app.exec();
}

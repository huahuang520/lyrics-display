#pragma once

#include <QtWidgets/QMainWindow>
#include <QTimer>
#include "ui_QtWidgetsApplication1.h"
#include "LyricWidget.h"

class QtWidgetsApplication1 : public QMainWindow
{
	Q_OBJECT

public:
	QtWidgetsApplication1(QWidget* parent = nullptr);
	~QtWidgetsApplication1();

public slots:
	void on_pushButton_clicked();

private:
	Ui::QtWidgetsApplication1Class ui;
	LyricWidget* lyric;
	QTimer* timer;
};


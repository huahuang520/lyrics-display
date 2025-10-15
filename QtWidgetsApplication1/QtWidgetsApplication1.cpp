#include "QtWidgetsApplication1.h"

QtWidgetsApplication1::QtWidgetsApplication1(QWidget* parent)
	: QMainWindow(parent)
{
	ui.setupUi(this);

	lyric = new LyricWidget;
	lyric->loadFromFile("C:/Users/hua.huang/Desktop/demoTest/QtMusic-master/Resource/不朽之罪.lrc");
	ui.verticalLayout->addWidget(lyric);

	// 模拟播放
	timer = new QTimer(this);
	static qint64 time = 0;
	connect(timer, &QTimer::timeout, this, [=]() mutable {
		time += 300;
		lyric->updatePosition(time);
		});
}

QtWidgetsApplication1::~QtWidgetsApplication1()
{}

void QtWidgetsApplication1::on_pushButton_clicked()
{
	timer->start(300);
}
#pragma once
#include <QWidget>
#include <QList>
#include <QTimer>
#include <QPropertyAnimation>
#include <QPainter>
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>
#include <QDebug>

/*
LyricWidget 类是一个自定义的 QWidget，用于：

加载 .lrc 歌词文件；

根据当前播放时间（updatePosition）自动滚动歌词；

让当前播放行平滑滚动居中；

在上下区域显示淡入淡出的遮罩，让歌词滚动更柔和自然
*/

class LyricWidget : public QWidget
{
	Q_OBJECT
		Q_PROPERTY(float offset READ offset WRITE setOffset)

public:
	explicit LyricWidget(QWidget* parent = nullptr);

	void loadFromFile(const QString& path);     // 加载歌词文件
	void updatePosition(qint64 positionMs);     // 更新时间位置（毫秒）

	float offset() const { return m_offset; }
	void setOffset(float v);

protected:
	void paintEvent(QPaintEvent* event) override;

private:
	//每一行歌词都记录时间（出现时刻）和内容
	struct Line {
		qint64 time;
		QString text;
	};

	QList<Line> m_lines; //所有行保存在 QVector<Line> m_lines; 中，并且按时间排序
	int m_currentIndex = -1; //当前播放到的歌词索引

	QFont m_font; //显示字体（微软雅黑 16pt）
	float m_offset = 0; //当前滚动偏移量（控制整体垂直平移）
	int m_lineHeight = 40; //每一行歌词的高度（间距）

	QPropertyAnimation* m_anim; //平滑滚动动画对象

	void smoothScrollTo(int newIndex);
};

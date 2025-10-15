#include "LyricWidget.h"
#include <QLinearGradient>
#include <QtMath>
#include <QPainterPath>

LyricWidget::LyricWidget(QWidget* parent)
	: QWidget(parent)
{
	//防止透明叠加绘制，提升绘制效率
	setAttribute(Qt::WA_OpaquePaintEvent);
	setAttribute(Qt::WA_StyledBackground);
	//设置微软雅黑字体，16pt。
	m_font.setFamily("Microsoft YaHei");
	m_font.setPointSize(16);
	//创建动画对象，绑定到属性 "offset" 上
	//当动画运行时，会自动调用 setOffset() 改变滚动偏移，从而产生平滑过渡
	m_anim = new QPropertyAnimation(this, "offset");
	//滚动时有“先快后慢”的自然减速感
	m_anim->setEasingCurve(QEasingCurve::OutCubic);
	m_anim->setDuration(400);
}

// ------------------- 加载 LRC 文件 -------------------
/*
清空原歌词；
打开文件；
使用正则 \[(\d{1,2}):(\d{1,2}(?:\.\d{1,3})?)\] 匹配时间标签；支持 [mm:ss.xx] 格式；
解析每一行中的所有时间标签；
取出时间标签后的文字部分；
生成 Line 对象（一个时间对应一行文字）；
按时间排序

例如：[00:12.00][00:15.00]Hello world 会生成两行时间点：
12.00s → Hello world  15.00s → Hello world
*/
void LyricWidget::loadFromFile(const QString& path)
{
	m_lines.clear();

	QFile file(path);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		qWarning() << "Lyric open failed:" << path;
		return;
	}

	QTextStream in(&file);
	QRegularExpression rx(R"(\[(\d{1,2}):(\d{1,2}(?:\.\d{1,3})?)\])"); // 支持 mm:ss.xx
	while (!in.atEnd()) {
		QString line = in.readLine().trimmed();
		if (line.isEmpty())
			continue;

		QRegularExpressionMatchIterator it = rx.globalMatch(line);
		QList<qint64> times;
		int lastPos = 0;

		while (it.hasNext()) {
			QRegularExpressionMatch m = it.next();
			int min = m.captured(1).toInt();
			double sec = m.captured(2).toDouble();
			qint64 ms = static_cast<qint64>((min * 60 + sec) * 1000.0);
			times.append(ms);
			lastPos = m.capturedEnd();
		}

		QString text = line.mid(lastPos).trimmed();
		if (!times.isEmpty() && !text.isEmpty()) {
			for (qint64 t : times)
				m_lines.append({ t, text });
		}
	}

	std::sort(m_lines.begin(), m_lines.end(),
		[](const Line& a, const Line& b) { return a.time < b.time; });

	qDebug() << "Lyric loaded:" << m_lines.size() << " lines";

	m_currentIndex = -1;
	m_offset = 0;
	update();
}

// ------------------- 更新时间位置 -------------------
/*
*根据当前播放时间找到应显示的歌词行。
*/
void LyricWidget::updatePosition(qint64 positionMs)
{
	if (m_lines.isEmpty())
		return;
	//二分查找
	int lo = 0, hi = m_lines.size() - 1, found = -1;
	while (lo <= hi) {
		int mid = (lo + hi) / 2;
		if (m_lines[mid].time <= positionMs) {
			found = mid;
			lo = mid + 1;
		}
		else {
			hi = mid - 1;
		}
	}
	//找到最后一个 time <= positionMs 的行号 → 当前歌词
	if (found != -1 && found != m_currentIndex) {
		//当发现新行号不等于当前行时：触发平滑滚动。
		smoothScrollTo(found);
	}
}

// ------------------- 平滑滚动 -------------------
//通过动画修改 m_offset，让当前歌词滚动到居中位置。
void LyricWidget::smoothScrollTo(int newIndex)
{
	if (newIndex < 0 || newIndex >= m_lines.size()) return;

	m_anim->stop();
	//每行歌词间距固定，偏移量 = 行号 × 行高。
	float start = m_offset;
	float end = static_cast<float>(newIndex * m_lineHeight); //当前行居中

	//动画参数:
	//时长根据滚动距离动态计算，越远滚动越久；
	//使用 OutCubic 曲线，滚动自然
	//最终动画会调用 setOffset() 连续刷新界面。
	int dist = std::abs(static_cast<int>(end - start));
	int duration = qBound(150, dist / 2, 700);
	m_anim->setDuration(duration);

	m_anim->setStartValue(start);
	m_anim->setEndValue(end);

	m_currentIndex = newIndex;
	m_anim->start();
}


// ------------------- 设置偏移 -------------------
void LyricWidget::setOffset(float v)
{
	//动画每次修改 offset 时会自动重绘界面
	//这里没有直接调用 repaint()，而是用更安全的 update()（延迟到下一帧绘制）
	if (qFuzzyCompare(v, m_offset))
		return;
	m_offset = v;
	update();
}

// ------------------- 绘制 -------------------
void LyricWidget::paintEvent(QPaintEvent*)
{
	QPainter p(this);
	//背景绘制
	p.fillRect(rect(), QColor("#202020"));
	//字体抗锯齿
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::TextAntialiasing);
	//计算中心行位置
	int centerY = height() / 2;

	for (int i = 0; i < m_lines.size(); ++i) {
		//遍历每行歌词,当前行垂直位置
		int y = centerY + (i * m_lineHeight) - static_cast<int>(m_offset);
		//超出视图边界的行跳过绘制：
		if (y < -m_lineHeight || y > height() + m_lineHeight)
			continue;

		// 计算当前行与中心距离，控制透明度,距离中心越远透明度越低
		int distance = std::abs(y - centerY);
		float fadeRatio = qBound(0.0f, 1.0f - (float)distance / (height() / 2.0f), 1.0f);
		int alpha = static_cast<int>(255 * fadeRatio);

		QFont f = m_font;
		QColor color;

		if (i == m_currentIndex) {
			// 当前行高亮效果
			f.setBold(true);
			f.setPointSizeF(m_font.pointSizeF() * 1.2); // 放大 20%

			color = QColor(0, 255, 136, 255); // 主绿色

			// 绘制发光
			QPainterPath path;
			path.addText(0, 0, f, m_lines[i].text);

			QRect textRect(0, y - m_lineHeight / 2, width(), m_lineHeight);
			QPointF pos(textRect.center().x() - path.boundingRect().width() / 2,
				textRect.center().y() + path.boundingRect().height() / 2);

			// 外发光层
			QPen glowPen(QColor(0, 255, 136, 120));
			glowPen.setWidth(6);
			p.setPen(glowPen);
			p.drawPath(path.translated(pos));

			// 正常文字层
			p.setFont(f);
			p.setPen(color);
			p.drawText(textRect, Qt::AlignCenter, m_lines[i].text);
		}
		else {
			// 普通行淡出
			color = QColor(180, 180, 180, alpha);
			p.setFont(f);
			p.setPen(color);
			//垂直居中、水平居中绘制
			QRect textRect(0, y - m_lineHeight / 2, width(), m_lineHeight);
			p.drawText(textRect, Qt::AlignCenter, m_lines[i].text);
		}
	}

	// ---- 上下渐变遮罩 ----
	////顶部从不透明到透明 → 实现“歌词淡出”效果,底部相反，透明到不透明,类似 QQ 音乐歌词滚动的视觉柔化
	QLinearGradient topGrad(0, 0, 0, height() * 0.25);
	topGrad.setColorAt(0.0, QColor(32, 32, 32, 255));
	topGrad.setColorAt(1.0, QColor(32, 32, 32, 0));
	p.fillRect(QRect(0, 0, width(), height() * 0.25), topGrad);

	QLinearGradient bottomGrad(0, height() * 0.75, 0, height());
	bottomGrad.setColorAt(0.0, QColor(32, 32, 32, 0));
	bottomGrad.setColorAt(1.0, QColor(32, 32, 32, 255));
	p.fillRect(QRect(0, height() * 0.75, width(), height() * 0.25), bottomGrad);
}

//没有特性的高亮显示
/*
void LyricWidget::paintEvent(QPaintEvent*)
{
	QPainter p(this);
	//背景绘制
	p.fillRect(rect(), QColor("#202020"));
	//字体抗锯齿
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::TextAntialiasing);
	p.setFont(m_font);
	//计算中心行位置
	int centerY = height() / 2;

	for (int i = 0; i < m_lines.size(); ++i) {
		//遍历每行歌词,当前行垂直位置
		int y = centerY + (i * m_lineHeight) - static_cast<int>(m_offset);
		//超出视图边界的行跳过绘制：
		if (y < -m_lineHeight || y > height() + m_lineHeight)
			continue;

		// 计算当前行与中心距离，控制透明度,距离中心越远透明度越低
		int distance = std::abs(y - centerY);
		float fadeRatio = qBound(0.0f, 1.0f - (float)distance / (height() / 2.0f), 1.0f);
		int alpha = static_cast<int>(255 * fadeRatio);

		//当前行绿色高亮（不透明），其他行灰色半透明
		QColor color = (i == m_currentIndex)
			? QColor(0, 255, 136, 255)
			: QColor(180, 180, 180, alpha);

		QFont f = m_font;
		if (i == m_currentIndex)
			f.setBold(true);
		p.setFont(f);
		p.setPen(color);

		//垂直居中、水平居中绘制
		QRect textRect(0, y - m_lineHeight / 2, width(), m_lineHeight);
		p.drawText(textRect, Qt::AlignCenter, m_lines[i].text);
	}

	// ---- 上下渐变遮罩 ----
	//顶部从不透明到透明 → 实现“歌词淡出”效果,底部相反，透明到不透明,类似 QQ 音乐歌词滚动的视觉柔化
	QLinearGradient topGrad(0, 0, 0, height() * 0.25);
	topGrad.setColorAt(0.0, QColor(32, 32, 32, 255));
	topGrad.setColorAt(1.0, QColor(32, 32, 32, 0));

	QLinearGradient bottomGrad(0, height() * 0.75, 0, height());
	bottomGrad.setColorAt(0.0, QColor(32, 32, 32, 0));
	bottomGrad.setColorAt(1.0, QColor(32, 32, 32, 255));

	p.fillRect(QRect(0, 0, width(), height() * 0.25), topGrad);
	p.fillRect(QRect(0, height() * 0.75, width(), height() * 0.25), bottomGrad);
}
*/
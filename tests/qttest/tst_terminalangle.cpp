// SPDX-License-Identifier: GPL-2.0-or-later
#include <QtTest>

#include <QDomDocument>

#include "properties/terminaldata.h"
#include "qetapp.h"

	// terminaldata.cpp and the files it needs call these; the
	// application is not linked
QString QETApp::m_interface_language;
QFont QETApp::diagramTextsFont(qreal size) { return QFont(QString(), int(size)); }
QETApp *QETApp::instance() { return nullptr; }
QETDiagramEditor *QETApp::diagramEditorAncestorOf(const QWidget *) { return nullptr; }

// The angle of a terminal in a symbol's definition: a terminal pointing
// between north, east, south and west, as the diverging leg of a turnout.
// Read from the "angle" attribute; a symbol without it reads as before.
class tst_terminalangle : public QObject
{
	Q_OBJECT

	static TerminalData read(const QString &attributes)
	{
		QDomDocument document;
		document.setContent(QStringLiteral("<terminal x=\"0\" y=\"0\" %1/>").arg(attributes));
		TerminalData data;
		data.fromXml(document.documentElement());
		return data;
	}

	static bool near(const QPointF &a, const QPointF &b) {
		return QLineF(a, b).length() < 1e-9;
	}

private slots:
	void terminalWithoutAngleReadsAsBefore()
	{
		const TerminalData data = read(QStringLiteral("orientation=\"e\""));
		QCOMPARE(data.m_angle, -1.0);
		QCOMPARE(int(data.m_orientation), int(Qet::East));
		QCOMPARE(data.outward(), QPointF(1, 0));
	}

	void angleGivesDirectionAndNearestOrientation_data()
	{
		QTest::addColumn<QString>("angle");
		QTest::addColumn<qreal>("read");
		QTest::addColumn<int>("orientation");
		QTest::newRow("turnout leg") << "30" << 30.0 << int(Qet::North);
		QTest::newRow("past half") << "50" << 50.0 << int(Qet::East);
		QTest::newRow("south east") << "150" << 150.0 << int(Qet::South);
		QTest::newRow("negative") << "-30" << 330.0 << int(Qet::North);
		QTest::newRow("over a turn") << "400" << 40.0 << int(Qet::North);
		QTest::newRow("west") << "260" << 260.0 << int(Qet::West);
	}

	void angleGivesDirectionAndNearestOrientation()
	{
		QFETCH(QString, angle);
		QFETCH(qreal, read);
		QFETCH(int, orientation);
			// The file's orientation is overruled by the angle
		const TerminalData data = tst_terminalangle::read(
				QStringLiteral("orientation=\"s\" angle=\"%1\"").arg(angle));
		QVERIFY(qAbs(data.m_angle - read) < 1e-9);
		QCOMPARE(int(data.m_orientation), orientation);
		const qreal radians = qDegreesToRadians(read);
		QVERIFY(near(data.outward(), QPointF(qSin(radians), -qCos(radians))));
	}

	void unreadableAngleIsIgnored()
	{
		for (const QString &angle : {QStringLiteral("nan"), QStringLiteral("inf"),
									 QStringLiteral("north"), QString()}) {
			const TerminalData data = read(
					QStringLiteral("orientation=\"w\" angle=\"%1\"").arg(angle));
			QCOMPARE(data.m_angle, -1.0);
			QCOMPARE(int(data.m_orientation), int(Qet::West));
		}
	}

	void normalizedAngleStaysInATurn()
	{
		QCOMPARE(TerminalData::normalizedAngle(360), 0.0);
		QCOMPARE(TerminalData::normalizedAngle(-90), 270.0);
		QCOMPARE(TerminalData::normalizedAngle(725), 5.0);
	}
};

QTEST_MAIN(tst_terminalangle)

#include "tst_terminalangle.moc"

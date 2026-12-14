// SPDX-License-Identifier: GPL-2.0-or-later
#include <QtTest>

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include "qettesttimeout.h"

#include "wirehops.h"

// Hops where two wires cross (issue #436). The geometry is tested on its
// own; the project setting is tested through the real binary: --resave
// must keep a <wire_crossings> element, and must not add one to a project
// that never had it, so existing projects save exactly as before.
class tst_wirehops : public QObject
{
	Q_OBJECT

	using Mode = WireHops::Mode;
	QTemporaryDir m_dir;
	int m_run = 0;

	static QVector<QPointF> line(QPointF a, QPointF b) { return {a, b}; }

		// Runs --resave on @p in, returns the saved file's text (empty on failure)
	QString resave(const QString &in)
	{
		const QString home = m_dir.filePath(QStringLiteral("home%1").arg(m_run));
		const QString tmp = m_dir.filePath(QStringLiteral("tmp%1").arg(m_run));
		const QString out = m_dir.filePath(QStringLiteral("out%1.qet").arg(m_run++));
		QDir().mkpath(home);
		QDir().mkpath(tmp);
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
		env.insert(QStringLiteral("HOME"), home);
		env.insert(QStringLiteral("XDG_CONFIG_HOME"), home + QStringLiteral("/.config"));
		env.insert(QStringLiteral("XDG_DATA_HOME"), home + QStringLiteral("/.local/share"));
		env.insert(QStringLiteral("TMPDIR"), tmp);

		QProcess proc;
		proc.setProcessEnvironment(env);
		proc.start(QStringLiteral(QET_TEST_BINARY_PATH), {QStringLiteral("--resave"), in, out});
		if (!proc.waitForFinished(QetTest::timeout(120000)) || proc.exitCode() != 0)
			return {};
		QFile file(out);
		if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
			return {};
		return QString::fromUtf8(file.readAll());
	}

private slots:
	void initTestCase()
	{
		QVERIFY(m_dir.isValid());
	}

	void modeNames()
	{
		QCOMPARE(int(WireHops::fromString(WireHops::toString(Mode::Horizontal))), int(Mode::Horizontal));
		QCOMPARE(int(WireHops::fromString(WireHops::toString(Mode::Vertical))), int(Mode::Vertical));
		QCOMPARE(int(WireHops::fromString(WireHops::toString(Mode::None))), int(Mode::None));
		QCOMPARE(int(WireHops::fromString(QStringLiteral("diagonal"))), int(Mode::None));
		QCOMPARE(int(WireHops::fromString(QString())), int(Mode::None));
	}

	void crossing_data()
	{
		QTest::addColumn<QVector<QPointF>>("wire");
		QTest::addColumn<QVector<QPointF>>("other");
		QTest::addColumn<int>("mode");
		QTest::addColumn<QList<QPointF>>("expected");

		const auto horizontal = line({0, 0}, {100, 0});
		const auto vertical = line({50, -20}, {50, 20});
		const int h = int(Mode::Horizontal), v = int(Mode::Vertical), none = int(Mode::None);

		QTest::newRow("off") << horizontal << vertical << none << QList<QPointF>();
		QTest::newRow("horizontal hops") << horizontal << vertical << h << QList<QPointF>{{50, 0}};
		QTest::newRow("horizontal mode, vertical wire") << vertical << horizontal << h << QList<QPointF>();
		QTest::newRow("vertical hops") << vertical << horizontal << v << QList<QPointF>{{50, 0}};
		QTest::newRow("vertical mode, horizontal wire") << horizontal << vertical << v << QList<QPointF>();
		QTest::newRow("reversed wire") << line({100, 0}, {0, 0}) << vertical << h << QList<QPointF>{{50, 0}};
		QTest::newRow("T: other ends on the wire") << horizontal << line({50, 0}, {50, 20}) << h << QList<QPointF>();
		QTest::newRow("T: other starts on the wire") << horizontal << line({50, -20}, {50, 0}) << h << QList<QPointF>();
		QTest::newRow("too near the wire's end") << horizontal << line({2, -20}, {2, 20}) << h << QList<QPointF>();
		QTest::newRow("parallel") << horizontal << line({0, 10}, {100, 10}) << h << QList<QPointF>();
		QTest::newRow("misses") << horizontal << line({150, -20}, {150, 20}) << h << QList<QPointF>();
		QTest::newRow("bent wire, second segment")
				<< QVector<QPointF>{{0, -40}, {0, 0}, {100, 0}} << vertical << h << QList<QPointF>{{50, 0}};
	}

	void crossing()
	{
		QFETCH(QVector<QPointF>, wire);
		QFETCH(QVector<QPointF>, other);
		QFETCH(int, mode);
		QFETCH(QList<QPointF>, expected);
		QCOMPARE(WireHops::crossings(wire, {other}, Mode(mode)), expected);
	}

	void closeCrossings()
	{
		const auto wire = line({0, 0}, {100, 0});
			// 6 apart: the arcs would overlap, so only the first hops
		QCOMPARE(WireHops::crossings(wire, {line({40, -20}, {40, 20}), line({46, -20}, {46, 20})}, Mode::Horizontal),
				 (QList<QPointF>{{40, 0}}));
			// 10 apart, one grid step: both hop, in the wire's order
		QCOMPARE(WireHops::crossings(wire, {line({60, -20}, {60, 20}), line({50, -20}, {50, 20})}, Mode::Horizontal),
				 (QList<QPointF>{{50, 0}, {60, 0}}));
	}

	void slantedCrossing_data()
	{
		QTest::addColumn<QVector<QPointF>>("wire");
		QTest::addColumn<QVector<QPointF>>("other");
		QTest::addColumn<int>("mode");
		QTest::addColumn<QList<QPointF>>("expected");

		const int h = int(Mode::Horizontal), v = int(Mode::Vertical);
			// A track leg at about 30 degrees, crossing x = 50 at y = 0
		const auto leg = line({0, 29}, {100, -29});
		const auto vertical = line({50, -40}, {50, 40});
		const auto horizontal = line({0, 0}, {100, 0});

		QTest::newRow("slanted over a vertical") << leg << vertical << h << QList<QPointF>{{50, 0}};
		QTest::newRow("vertical under a slanted") << vertical << leg << h << QList<QPointF>();
		QTest::newRow("horizontal over a slanted") << horizontal << leg << h << QList<QPointF>{{50, 0}};
		QTest::newRow("slanted under a horizontal") << leg << horizontal << h << QList<QPointF>();
		QTest::newRow("vertical mode, vertical over a slanted") << vertical << leg << v << QList<QPointF>{{50, 0}};
		QTest::newRow("vertical mode, slanted under a vertical") << leg << vertical << v << QList<QPointF>();
		QTest::newRow("slanted, other ends on it") << leg << line({50, 0}, {50, 40}) << h << QList<QPointF>();
		QTest::newRow("slanted, misses") << leg << line({150, -40}, {150, 40}) << h << QList<QPointF>();
		QTest::newRow("slanted, too near its end") << leg << line({2, -40}, {2, 40}) << h << QList<QPointF>();
			// Legs of a turnout meeting at about 6 and 20 degrees
		QTest::newRow("horizontal over a shallow slant") << horizontal << line({0, 5}, {100, -5}) << h << QList<QPointF>();
		QTest::newRow("shallow slant over a slant") << line({0, 5}, {100, -5}) << line({0, -5}, {100, 5}) << h << QList<QPointF>();
		QTest::newRow("horizontal over a 20 degree slant") << horizontal << line({0, 18}, {100, -18}) << h << QList<QPointF>{{50, 0}};
	}

	void slantedCrossing()
	{
		QFETCH(QVector<QPointF>, wire);
		QFETCH(QVector<QPointF>, other);
		QFETCH(int, mode);
		QFETCH(QList<QPointF>, expected);
		const QList<QPointF> actual = WireHops::crossings(wire, {other}, Mode(mode));
		QCOMPARE(actual.size(), expected.size());
		for (int i = 0 ; i < actual.size() ; ++i) {
			QVERIFY(QLineF(actual.at(i), expected.at(i)).length() < 0.01);
		}
	}

	void equallySlantedWiresHopOnce()
	{
			// Mirrored legs crossing at (50, 0): exactly one of them hops
		const auto rising = line({0, 40}, {100, -40});
		const auto falling = line({0, -40}, {100, 40});
		for (Mode mode : {Mode::Horizontal, Mode::Vertical}) {
			const int hops = WireHops::crossings(rising, {falling}, mode).size()
					+ WireHops::crossings(falling, {rising}, mode).size();
			QCOMPARE(hops, 1);
		}
	}

	void slantedPathArcs_data()
	{
		QTest::addColumn<QVector<QPointF>>("wire");
		QTest::addColumn<int>("mode");

		QTest::newRow("rising, horizontal mode") << line({0, 40}, {100, -40}) << int(Mode::Horizontal);
		QTest::newRow("rising backwards") << line({100, -40}, {0, 40}) << int(Mode::Horizontal);
		QTest::newRow("falling, horizontal mode") << line({0, -40}, {100, 40}) << int(Mode::Horizontal);
		QTest::newRow("rising, vertical mode") << line({0, 40}, {100, -40}) << int(Mode::Vertical);
		QTest::newRow("falling backwards, vertical mode") << line({100, 40}, {0, -40}) << int(Mode::Vertical);
	}

	void slantedPathArcs()
	{
		QFETCH(QVector<QPointF>, wire);
		QFETCH(int, mode);

		const QPointF hop(50, 0);
		const QPainterPath path = WireHops::path(wire, {hop}, Mode(mode));
		QCOMPARE(path.pointAtPercent(0), wire.first());
		QVERIFY(QLineF(path.pointAtPercent(1), wire.last()).length() < 0.01);

			// The arc bulges a hop radius off the line, on the mode's side:
			// above for horizontal hops, on the right for vertical ones
		const QLineF line(wire.first(), wire.last());
		QPointF normal(line.dy(), -line.dx());
		normal /= line.length();
		const QPointF side = Mode(mode) == Mode::Horizontal ? QPointF(0, -1)
															: QPointF(1, 0);
		if (normal.x() * side.x() + normal.y() * side.y() < 0) {
			normal = -normal;
		}
		qreal farthest = 0;
		for (int i = 0 ; i <= 400 ; ++i) {
			const QPointF offset = path.pointAtPercent(i / 400.0) - wire.first();
			farthest = qMax(farthest, offset.x() * normal.x() + offset.y() * normal.y());
		}
		QVERIFY2(qAbs(farthest - WireHops::radius) < 0.05,
				 qPrintable(QStringLiteral("arc height %1").arg(farthest)));
	}

		//A wire hops over a track (passed as under) on any of its
		//segments, whatever the mode; never at a shallow angle
	void alwaysHopsOverTracks()
	{
		const auto vertical = line({50, -40}, {50, 40});
		const auto horizontal = line({0, 0}, {100, 0});
		QCOMPARE(WireHops::crossings(vertical, {}, Mode::Horizontal, {horizontal}),
				 (QList<QPointF>{{50, 0}}));
		QCOMPARE(WireHops::crossings(horizontal, {}, Mode::Vertical, {vertical}),
				 (QList<QPointF>{{50, 0}}));
		QCOMPARE(WireHops::crossings(horizontal, {}, Mode::Horizontal, {vertical}),
				 (QList<QPointF>{{50, 0}}));
		QCOMPARE(WireHops::crossings(horizontal, {}, Mode::Horizontal,
									 {line({0, 5}, {100, -5})}),
				 QList<QPointF>());
		QCOMPARE(WireHops::crossings(vertical, {}, Mode::None, {horizontal}),
				 QList<QPointF>());
			//Not under: a vertical wire still does not hop in horizontal mode
		QCOMPARE(WireHops::crossings(vertical, {horizontal}, Mode::Horizontal),
				 QList<QPointF>());
	}

		//Points where a wire runs straight on go; corners and turns back stay
	void straightened()
	{
		QCOMPARE(WireHops::straightened({{0, 0}, {10, 0}, {10, 0}, {50, 0}, {50, 40}}),
				 (QVector<QPointF>{{0, 0}, {50, 0}, {50, 40}}));
		QCOMPARE(WireHops::straightened({{0, 0}, {50, 0}, {20, 0}}),
				 (QVector<QPointF>{{0, 0}, {50, 0}, {20, 0}}));
	}

		//A crossing on a point where a wire runs straight on, or on the
		//bend of a track going through the wire, still hops
	void hopOnAPointOfTheWire()
	{
		const auto horizontal = line({0, 0}, {100, 0});
		const QVector<QPointF> jointed{{50, -40}, {50, 0}, {50, 40}};
		QCOMPARE(WireHops::crossings(jointed, {}, Mode::Horizontal, {horizontal}),
				 (QList<QPointF>{{50, 0}}));
			//Over a square wire, a crossing on a point in line still does
			//not hop, with or without a track elsewhere
		const QVector<QPointF> flat{{0, 0}, {50, 0}, {100, 0}};
		const auto upright = line({50, -40}, {50, 40});
		const auto far_track = line({0, 100}, {100, 140});
		QCOMPARE(WireHops::crossings(flat, {upright}, Mode::Horizontal), QList<QPointF>());
		QCOMPARE(WireHops::crossings(flat, {upright}, Mode::Horizontal, {far_track}),
				 QList<QPointF>());
			//Hops over wires and tracks together, in the order of the wire
		const QVector<QPointF> long_wire{{0, 0}, {50, 0}, {200, 0}};
		QCOMPARE(WireHops::crossings(long_wire, {line({150, -40}, {150, 40})},
									 Mode::Horizontal, {line({50, -40}, {50, 40})}),
				 (QList<QPointF>{{50, 0}, {150, 0}}));

		const auto vertical = line({50, -40}, {50, 40});
		const QVector<QPointF> through{{0, -20}, {50, 0}, {100, 20}};
		const QVector<QPointF> touching{{0, -20}, {50, 0}, {0, 20}};
		const QVector<QPointF> shallow{{0, -2}, {50, 0}, {100, 2}};
		const QVector<QPointF> square{{20, -10}, {50, -10}, {50, 10}, {80, 10}};
		QCOMPARE(WireHops::crossings(vertical, {}, Mode::Horizontal, {through}),
				 (QList<QPointF>{{50, 0}}));
		QCOMPARE(WireHops::crossings(vertical, {}, Mode::Horizontal, {touching}),
				 QList<QPointF>());
		QCOMPARE(WireHops::crossings(horizontal, {}, Mode::Horizontal, {shallow}),
				 QList<QPointF>());
			//A track running along the wire for a while is no crossing
		QCOMPARE(WireHops::crossings(vertical, {}, Mode::Horizontal, {square}),
				 QList<QPointF>());
	}

		//A hop on a segment across the mode bulges a hop radius out, on
		//the side of the other mode: right of a vertical segment, above
		//a horizontal one
	void pathArcAcrossTheMode_data()
	{
		QTest::addColumn<QVector<QPointF>>("wire");
		QTest::addColumn<int>("mode");
		QTest::addColumn<QPointF>("side");
		QTest::newRow("down, horizontal mode") << line({50, -40}, {50, 40})
				<< int(Mode::Horizontal) << QPointF(1, 0);
		QTest::newRow("up, horizontal mode") << line({50, 40}, {50, -40})
				<< int(Mode::Horizontal) << QPointF(1, 0);
		QTest::newRow("right, vertical mode") << line({0, 0}, {100, 0})
				<< int(Mode::Vertical) << QPointF(0, -1);
		QTest::newRow("left, vertical mode") << line({100, 0}, {0, 0})
				<< int(Mode::Vertical) << QPointF(0, -1);
	}

	void pathArcAcrossTheMode()
	{
		QFETCH(QVector<QPointF>, wire);
		QFETCH(int, mode);
		QFETCH(QPointF, side);
		const QPointF hop(50, 0);
		const QPainterPath path = WireHops::path(wire, {hop}, Mode(mode));
		QCOMPARE(path.pointAtPercent(0), wire.first());
		QVERIFY(QLineF(path.pointAtPercent(1), wire.last()).length() < 0.01);
		qreal farthest = 0, other_side = 0;
		for (int i = 0 ; i <= 400 ; ++i) {
			const QPointF offset = path.pointAtPercent(i / 400.0) - hop;
			const qreal out = offset.x() * side.x() + offset.y() * side.y();
			farthest = qMax(farthest, out);
			other_side = qMin(other_side, out);
		}
		QVERIFY2(qAbs(farthest - WireHops::radius) < 0.05,
				 qPrintable(QStringLiteral("arc height %1").arg(farthest)));
		QVERIFY(other_side > -0.01);
	}

	void pathWithoutHopsIsThePlainWire()
	{
		const QVector<QPointF> wire{{0, -40}, {0, 0}, {100, 0}};
		QPainterPath plain;
		plain.moveTo(wire.at(0));
		plain.lineTo(wire.at(1));
		plain.lineTo(wire.at(2));
		QCOMPARE(WireHops::path(wire, {}, Mode::Horizontal), plain);
		QCOMPARE(WireHops::path(wire, {{50, 0}}, Mode::None), plain);
	}

	void pathArcs_data()
	{
		QTest::addColumn<QVector<QPointF>>("wire");
		QTest::addColumn<int>("mode");
		QTest::addColumn<QRectF>("bounds");

		const qreal r = WireHops::radius;
			// The arc goes above a horizontal wire, right of a vertical one,
			// whichever way the wire runs
		QTest::newRow("left to right") << line({0, 0}, {100, 0}) << int(Mode::Horizontal)
									   << QRectF(0, -r, 100, r);
		QTest::newRow("right to left") << line({100, 0}, {0, 0}) << int(Mode::Horizontal)
									   << QRectF(0, -r, 100, r);
		QTest::newRow("top to bottom") << line({50, -20}, {50, 20}) << int(Mode::Vertical)
									   << QRectF(50, -20, r, 40);
		QTest::newRow("bottom to top") << line({50, 20}, {50, -20}) << int(Mode::Vertical)
									   << QRectF(50, -20, r, 40);
	}

	void pathArcs()
	{
		QFETCH(QVector<QPointF>, wire);
		QFETCH(int, mode);
		QFETCH(QRectF, bounds);

		const QPointF hop(50, 0);
		const QPainterPath path = WireHops::path(wire, {hop}, Mode(mode));
		const QRectF actual = path.boundingRect();
		QVERIFY2(qAbs(actual.left() - bounds.left()) < 0.01 && qAbs(actual.top() - bounds.top()) < 0.01
				 && qAbs(actual.right() - bounds.right()) < 0.01 && qAbs(actual.bottom() - bounds.bottom()) < 0.01,
				 qPrintable(QStringLiteral("bounds %1,%2 %3x%4").arg(actual.x()).arg(actual.y())
							.arg(actual.width()).arg(actual.height())));
		QCOMPARE(path.pointAtPercent(0), wire.first());
		QCOMPARE(path.pointAtPercent(1), wire.last());
	}

	void savedSettingSurvivesResave()
	{
		const QString fixture = QFINDTESTDATA("fixtures/wiring_list_arrows.qet");
		QVERIFY2(!fixture.isEmpty(), "fixture project not found");

			// The fixture has no setting: a resave must not add one
		const QString plain = resave(fixture);
		QVERIFY2(!plain.isEmpty(), "--resave failed");
		QVERIFY(!plain.contains(QLatin1String("wire_crossings")));

			// With the setting, a resave keeps it
		QFile source(fixture);
		QVERIFY(source.open(QIODevice::ReadOnly | QIODevice::Text));
		QString text = QString::fromUtf8(source.readAll());
		const int newdiagrams = text.indexOf(QLatin1String("<newdiagrams"));
		QVERIFY(newdiagrams > 0);
		text.insert(newdiagrams, QStringLiteral("<wire_crossings hop=\"vertical\"/>\n    "));
		const QString with_setting = m_dir.filePath(QStringLiteral("with_setting.qet"));
		QFile out(with_setting);
		QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Text));
		out.write(text.toUtf8());
		out.close();

		const QString saved = resave(with_setting);
		QVERIFY2(!saved.isEmpty(), "--resave failed");
		QVERIFY2(saved.contains(QLatin1String("<wire_crossings hop=\"vertical\"/>")),
				 "the setting was lost on save");
	}
};

QTEST_GUILESS_MAIN(tst_wirehops)

#include "tst_wirehops.moc"

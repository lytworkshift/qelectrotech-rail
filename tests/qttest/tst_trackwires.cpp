// SPDX-License-Identifier: GPL-2.0-or-later
#include <QtTest>

#include <QDir>
#include <QDomDocument>
#include <QFile>
#include <QLineF>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include "qettesttimeout.h"

#include "conductorproperties.h"
#include "qetapp.h"
#include "trackbends.h"
#include "wirecorners.h"
#include "wirehops.h"

	// qet.cpp needs it; the application is not linked
QString QETApp::m_interface_language;

// Track wires (straight at any angle, through bends the user places) and
// curves at the corners of a wire. The geometry and the properties are
// tested on their own; the project file through the real binary: --resave
// must keep a track wire as it was, and must add nothing to a project
// without one, so existing projects save exactly as before.
class tst_trackwires : public QObject
{
	Q_OBJECT

	QTemporaryDir m_dir;
	int m_run = 0;

	static bool near(const QPointF &a, const QPointF &b, qreal tolerance = 0.01) {
		return QLineF(a, b).length() < tolerance;
	}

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

		// The fixture with its first wire made a track with one bend,
		// curved by @p radius; written to a file, whose path is returned
	QString withTrack(const QString &radius)
	{
		QFile source(QFINDTESTDATA("fixtures/wiring_list_arrows.qet"));
		if (!source.open(QIODevice::ReadOnly | QIODevice::Text))
			return {};
		QString text = QString::fromUtf8(source.readAll());
		const int conductor = text.indexOf(QLatin1String("<conductor "));
		if (conductor < 0)
			return {};
		text.insert(conductor + int(qstrlen("<conductor ")),
					QStringLiteral("routing=\"track\" corner_radius=\"%1\" ").arg(radius));
		const int open_end = text.indexOf(QLatin1Char('>'), conductor);
		text.insert(open_end + 1,
					QStringLiteral("<trackbend terminal=\"1\" x=\"20\" y=\"-30\"/>"));
		const QString path = m_dir.filePath(QStringLiteral("track_%1_%2.qet")
											.arg(radius).arg(m_run++));
		QFile out(path);
		if (!out.open(QIODevice::WriteOnly | QIODevice::Text))
			return {};
		out.write(text.toUtf8());
		return path;
	}

		// Runs --export-dxf on @p in, returns the number of polyline
		// points on the wires layer of all the folios (-1 on failure),
		// and their bulges, if any, in @p bulges; each point and its
		// bulge (0 for none) in @p points
	int wireVertices(const QString &in, QList<double> *bulges = nullptr,
					 QList<QPair<QPointF, double>> *points = nullptr)
	{
		const QString out = m_dir.filePath(QStringLiteral("dxf%1").arg(m_run++));
		QDir().mkpath(out);
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
		QProcess proc;
		proc.setProcessEnvironment(env);
		proc.start(QStringLiteral(QET_TEST_BINARY_PATH), {QStringLiteral("--export-dxf"), in, out});
		if (!proc.waitForFinished(QetTest::timeout(120000)) || proc.exitCode() != 0)
			return -1;
		int vertices = 0;
		const QStringList files = QDir(out).entryList({QStringLiteral("*.dxf")});
		for (const QString &name : files)
		{
			QFile file(QDir(out).filePath(name));
			if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
				return -1;
			const QStringList values = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
			for (int i = 0 ; i + 3 < values.size() ; ++i)
			{
				if (values.at(i).trimmed() != QLatin1String("VERTEX")
					|| values.at(i + 2).trimmed() != QLatin1String("QET_WIRES"))
					continue;
				++vertices;
					// The codes of this vertex, up to the next entity
				QPointF point;
				double bulge = 0;
				for (int j = i + 3 ; j + 1 < values.size()
					 && values.at(j).trimmed() != QLatin1String("0") ; j += 2)
				{
					const QString code = values.at(j).trimmed();
					const double value = values.at(j + 1).trimmed().toDouble();
					if (code == QLatin1String("10")) point.setX(value);
					else if (code == QLatin1String("20")) point.setY(value);
					else if (code == QLatin1String("42")) {
						bulge = value;
						if (bulges) bulges->append(value);
					}
				}
				if (points) points->append({point, bulge});
			}
		}
		return files.isEmpty() ? -1 : vertices;
	}

		// The <conductor> elements of @p text that are track wires
	static QList<QDomElement> trackConductors(const QString &text, QDomDocument &document)
	{
		document.setContent(text);
		QList<QDomElement> tracks;
		const QDomNodeList all = document.elementsByTagName(QStringLiteral("conductor"));
		for (int i = 0 ; i < all.count() ; ++i)
			if (all.at(i).toElement().hasAttribute(QStringLiteral("routing")))
				tracks.append(all.at(i).toElement());
		return tracks;
	}

private slots:
	void initTestCase()
	{
		QVERIFY(m_dir.isValid());
	}

		// --- Curves at the corners ---

	void squareCornersWithoutRadius()
	{
		const QVector<QPointF> wire{{0, 0}, {100, 0}, {100, 50}};
		const QPainterPath path = WireCorners::path(wire, 0);
		QCOMPARE(path.elementCount(), 3);
		QCOMPARE(QPointF(path.elementAt(1)), QPointF(100, 0));
		QCOMPARE(path.length(), 150.0);
	}

	void squareCornerBecomesQuarterCircle()
	{
		const QVector<QPointF> wire{{0, 0}, {100, 0}, {100, 50}};
		const QList<WireCorners::Corner> corners = WireCorners::corners(wire, 10);
		QCOMPARE(corners.size(), 1);
		QVERIFY(near(corners.first().in, QPointF(90, 0)));
		QVERIFY(near(corners.first().out, QPointF(100, 10)));
		QCOMPARE(corners.first().radius, 10.0);

			// Every point of the curve is one radius from the circle's centre
		const QPainterPath path = WireCorners::path(wire, 10);
		const QPointF centre(90, 10);
		const qreal start = (90.0 - 0.01) / path.length();
		const qreal end = (90.0 + M_PI * 5) / path.length();
		for (qreal t = start ; t <= end ; t += 0.002)
			QVERIFY2(qAbs(QLineF(centre, path.pointAtPercent(t)).length() - 10) < 0.05,
					 qPrintable(QString::number(t)));
		QVERIFY(near(path.pointAtPercent(1), QPointF(100, 50)));
	}

	void curveFitsBetweenTwoCorners()
	{
			// The middle part is 20 long: each curve may take half of it
		const QVector<QPointF> wire{{0, 0}, {100, 0}, {100, 20}, {200, 20}};
		const QList<WireCorners::Corner> corners = WireCorners::corners(wire, 50);
		QCOMPARE(corners.size(), 2);
		QCOMPARE(corners.at(0).radius, 10.0);
		QCOMPARE(corners.at(1).radius, 10.0);
		QVERIFY(near(corners.at(0).out, corners.at(1).in));
	}

	void slantedBendIsRounded()
	{
			// A track turning 30 degrees, as a turnout's diverging leg
		const QPointF bend(100, 0);
		const QPointF away = bend + QPointF(qCos(qDegreesToRadians(30.0)),
											qSin(qDegreesToRadians(30.0))) * 100;
		const QList<WireCorners::Corner> corners
				= WireCorners::corners({{0, 0}, bend, away}, 40);
		QCOMPARE(corners.size(), 1);
		QVERIFY(qAbs(corners.first().angle - qDegreesToRadians(150.0)) < 1e-9);
		const qreal tangent = 40 * qTan(qDegreesToRadians(15.0));
		QVERIFY(qAbs(QLineF(bend, corners.first().in).length() - tangent) < 1e-9);
		QVERIFY(qAbs(QLineF(bend, corners.first().out).length() - tangent) < 1e-9);
	}

	void straightPointsAreNoCorners()
	{
		const QVector<QPointF> wire{{0, 0}, {0, 0}, {50, 0}, {100, 0}, {100, 40}};
		const QVector<QPointF> simple = WireCorners::simplified(wire);
		QCOMPARE(simple, QVector<QPointF>({{0, 0}, {100, 0}, {100, 40}}));
		QCOMPARE(WireCorners::corners(simple, 10).size(), 1);
	}

	void wireTurningBackKeepsItsCorner()
	{
		const QVector<QPointF> wire{{0, 0}, {100, 0}, {50, 0}};
		QVERIFY(WireCorners::corners(wire, 10).isEmpty());
		QCOMPARE(WireCorners::path(wire, 10).length(), 150.0);
	}

	void handleGivesBackItsRadius()
	{
		const QVector<QPointF> wire{{0, 0}, {100, 0}, {100, 100}};
		for (const qreal radius : {0.0, 7.0, 25.0}) {
			const WireCorners::Corner corner = WireCorners::corners(wire, radius).first();
			QCOMPARE(corner.radius, radius);
			const qreal back = WireCorners::radiusForHandle(corner, WireCorners::handle(corner));
			QVERIFY2(qAbs(back - radius) < 1e-6, qPrintable(QString::number(back)));
		}
			// Past the corner, outside the wire: square
		const WireCorners::Corner corner = WireCorners::corners(wire, 10).first();
		QCOMPARE(WireCorners::radiusForHandle(corner, QPointF(120, -20)), 0.0);
	}

	void handleStaysClearOfAShallowBend()
	{
			// A track bending 30 degrees: the curve hardly leaves the
			// corner, the handle stands well inside it all the same
		const QVector<QPointF> wire{{0, 0}, {100, 0}, {186.6, 50}};
		const WireCorners::Corner corner = WireCorners::corners(wire, 40).first();
		const qreal to_curve = 40 / qSin(corner.angle / 2) - 40;
		QVERIFY(to_curve < 2);
		const QPointF handle = WireCorners::handle(corner, 20);
		QVERIFY(QLineF(corner.point, handle).length() > to_curve + 20);
		QVERIFY(qAbs(WireCorners::radiusForHandle(corner, handle, 20) - 40) < 1e-3);
			// Dragged 10 further in, the radius grows by 40, not by 280
		const QPointF further = handle + corner.bisector * 10;
		QVERIFY(qAbs(WireCorners::radiusForHandle(corner, further, 20) - 80) < 1e-3);
			// Never nearer than handle_gap
		QCOMPARE(WireCorners::handle(corner, 1), WireCorners::handle(corner));
	}

	void hopsAndCurvesTogether()
	{
		const QVector<QPointF> wire{{0, 0}, {100, 0}, {100, 50}};
			// A hop on the straight part is drawn, one on the curve is not
		const QPainterPath both = WireHops::path(wire, {{50, 0}}, WireHops::Mode::Horizontal, 10);
		const QPainterPath curve_only = WireCorners::path(wire, 10);
		QVERIFY(both.length() > curve_only.length() + 1);
		const QPainterPath on_curve = WireHops::path(wire, {{95, 0}}, WireHops::Mode::Horizontal, 10);
		QCOMPARE(on_curve.length(), curve_only.length());
	}

		// --- Bends of a track wire ---

	void bendsFollowTheNearerTerminal()
	{
		const QPointF start(0, 0), end(300, 0);
		const TrackBends track = TrackBends::fromPoints({{50, 20}, {250, 20}}, start, end);
		QCOMPARE(track.bends().at(0).terminal, 1);
		QCOMPARE(track.bends().at(1).terminal, 2);

			// Terminal 2 moved alone: only the bend near it goes along
		const QVector<QPointF> moved = track.points(start, end + QPointF(0, 40));
		QCOMPARE(moved.at(0), QPointF(50, 20));
		QCOMPARE(moved.at(1), QPointF(250, 60));

			// Both moved: the whole wire goes
		const QPointF step(30, -10);
		QCOMPARE(track.points(start + step, end + step),
				 QVector<QPointF>({QPointF(80, 10), QPointF(280, 10)}));
	}

	void bendsThroughTheWire()
	{
		const TrackBends track = TrackBends::fromPoints({{100, 50}}, {0, 0}, {200, 0});
		QCOMPARE(track.wire({0, 0}, {200, 0}),
				 QVector<QPointF>({QPointF(0, 0), QPointF(100, 50), QPointF(200, 0)}));
	}

		//Turning the bends at one end leaves those at the other
	void bendsTurnAtOneEnd()
	{
		const TrackBends track = TrackBends::fromPoints(
					{{50, 20}, {250, 20}}, {0, 0}, {300, 0});
		const TrackBends turned = track.turned(1, QTransform().rotate(90));
		QCOMPARE(turned.points({0, 0}, {300, 0}).first(), QPointF(-20, 50));
		QCOMPARE(turned.points({0, 0}, {300, 0}).last(), QPointF(250, 20));
		QCOMPARE(turned.turned(1, QTransform().rotate(-90)), track);
	}

	void bendInLineIsTakenAway()
	{
		const QPointF start(0, 0), end(200, 0);
		const TrackBends track = TrackBends::fromPoints(
				{{50, 20.1}, {100, 40}, {200, 0}}, start, end);
		const TrackBends kept = track.withoutStraightBends(start, end);
		QCOMPARE(kept.points(start, end), QVector<QPointF>({QPointF(100, 40)}));

			// A bend folding the wire back stays: it is not in line
		const TrackBends back = TrackBends::fromPoints({{250, 0}}, start, end);
		QCOMPARE(back.withoutStraightBends(start, end).count(), 1);
	}

	void bendsInAndOutOfXml()
	{
		const TrackBends track = TrackBends::fromPoints({{40, -30}, {260, 30}}, {0, 0}, {300, 0});
		QDomDocument document;
		QDomElement conductor = document.createElement(QStringLiteral("conductor"));
		track.toXml(document, conductor);
		QCOMPARE(conductor.elementsByTagName(QStringLiteral("trackbend")).count(), 2);
		QCOMPARE(TrackBends::fromXml(conductor), track);
	}

	void unreadableBendIsLeftOut()
	{
		QDomDocument document;
		document.setContent(QStringLiteral(
				"<conductor><trackbend terminal=\"1\" x=\"nan\" y=\"0\"/>"
				"<trackbend terminal=\"2\" x=\"5\" y=\"inf\"/>"
				"<trackbend terminal=\"2\" x=\"-10\" y=\"20\"/></conductor>"));
		const TrackBends track = TrackBends::fromXml(document.documentElement());
		QCOMPARE(track.count(), 1);
		QCOMPARE(track.bends().first().terminal, 2);
		QCOMPARE(track.bends().first().offset, QPointF(-10, 20));
	}

		// --- Wire properties ---

	void squareWireWritesNothingNew()
	{
		const ConductorProperties properties;
		for (const auto &attribute : properties.attributes()) {
			QVERIFY(attribute.first != QLatin1String("routing"));
			QVERIFY(attribute.first != QLatin1String("corner_radius"));
		}
	}

	void trackAndRadiusInAndOutOfXml()
	{
		ConductorProperties properties;
		properties.m_routing = ConductorProperties::Routing::Track;
		properties.m_corner_radius = 12.5;
		QDomDocument document;
		QDomElement element = document.createElement(QStringLiteral("conductor"));
		properties.toXml(element);
		QCOMPARE(element.attribute(QStringLiteral("routing")), QStringLiteral("track"));
		QCOMPARE(element.attribute(QStringLiteral("corner_radius")), QStringLiteral("12.5"));

		ConductorProperties read;
		read.fromXml(element);
		QCOMPARE(read.m_routing, ConductorProperties::Routing::Track);
		QCOMPARE(read.m_corner_radius, 12.5);

			// A change of either is a change of the properties, or
			// setting them would leave the wire as it was
		ConductorProperties square = read;
		square.m_routing = ConductorProperties::Routing::Orthogonal;
		QVERIFY(square != read);
		ConductorProperties sharp = read;
		sharp.m_corner_radius = 0;
		QVERIFY(sharp != read);
	}

	void badRadiusReadsAsSquare()
	{
		for (const QString &value : {QStringLiteral("-4"), QStringLiteral("nan"),
									 QStringLiteral("inf"), QStringLiteral("x")}) {
			QDomDocument document;
			QDomElement element = document.createElement(QStringLiteral("conductor"));
			element.setAttribute(QStringLiteral("corner_radius"), value);
			element.setAttribute(QStringLiteral("routing"), QStringLiteral("zigzag"));
			ConductorProperties read;
			read.fromXml(element);
			QCOMPARE(read.m_corner_radius, 0.0);
			QCOMPARE(read.m_routing, ConductorProperties::Routing::Orthogonal);
		}
	}

	void editKeepsUntouchedRouting()
	{
			// An edit of the colour of several wires leaves each its routing
		ConductorProperties track;
		track.m_routing = ConductorProperties::Routing::Track;
		track.m_corner_radius = 20;
		ConductorProperties before;
		ConductorProperties after = before;
		after.color = Qt::red;
		track.applyChanges(before, after);
		QCOMPARE(track.m_routing, ConductorProperties::Routing::Track);
		QCOMPARE(track.m_corner_radius, 20.0);

		after.m_routing = ConductorProperties::Routing::Track;
		ConductorProperties square;
		square.applyChanges(before, after);
		QCOMPARE(square.m_routing, ConductorProperties::Routing::Track);
	}

	void radiusIsWhatThePropertiesShow()
	{
			// To a tenth and at most the largest radius, so an edit of
			// another field never changes the radius the box shows
		QCOMPARE(ConductorProperties::validCornerRadius(12.25), 12.3);
		QCOMPARE(ConductorProperties::validCornerRadius(8), 8.0);
		QCOMPARE(ConductorProperties::validCornerRadius(5000),
				 ConductorProperties::maxCornerRadius());
		QCOMPARE(ConductorProperties::validCornerRadius(qInf()), 0.0);
	}

	void shapeNeverTravelsAlongThePotential()
	{
		ConductorProperties track;
		track.m_routing = ConductorProperties::Routing::Track;
		track.m_corner_radius = 20;
		const ConductorProperties square;

			// Wires differing only in their shape hold the same values
		QVERIFY(track.sameValuesAs(square));
		ConductorProperties red = track;
		red.color = Qt::red;
		QVERIFY(!red.sameValuesAs(square));

			// What a wire takes from its potential leaves its own shape
		const ConductorProperties kept = red.withShapeOf(square);
		QCOMPARE(kept.m_routing, ConductorProperties::Routing::Orthogonal);
		QCOMPARE(kept.m_corner_radius, 0.0);
		QCOMPARE(kept.color, QColor(Qt::red));

		ConductorProperties joining = square;
		joining.applyForEqualAttributes({track, track});
		QCOMPARE(joining.m_routing, ConductorProperties::Routing::Orthogonal);
		QCOMPARE(joining.m_corner_radius, 0.0);
		joining.applyForEqualAttributes({track});
		QCOMPARE(joining.m_routing, ConductorProperties::Routing::Orthogonal);
	}

		// --- Through the real binary ---

	void projectWithoutTracksSavesAsBefore()
	{
		const QString fixture = QFINDTESTDATA("fixtures/wiring_list_arrows.qet");
		QVERIFY2(!fixture.isEmpty(), "fixture project not found");
		const QString saved = resave(fixture);
		QVERIFY2(!saved.isEmpty(), "--resave failed");
		QVERIFY(!saved.contains(QLatin1String("routing=")));
		QVERIFY(!saved.contains(QLatin1String("corner_radius=")));
		QVERIFY(!saved.contains(QLatin1String("trackbend")));
	}

	void trackWireSurvivesResave()
	{
		const QString fixture = QFINDTESTDATA("fixtures/wiring_list_arrows.qet");
		QVERIFY2(!fixture.isEmpty(), "fixture project not found");
		QFile source(fixture);
		QVERIFY(source.open(QIODevice::ReadOnly | QIODevice::Text));
		QString text = QString::fromUtf8(source.readAll());

			// The first wire becomes a track with a curve and one bend
		const int conductor = text.indexOf(QLatin1String("<conductor "));
		QVERIFY(conductor > 0);
		text.insert(conductor + int(qstrlen("<conductor ")),
					QStringLiteral("routing=\"track\" corner_radius=\"8\" "));
		const int open_end = text.indexOf(QLatin1Char('>'), conductor);
		QVERIFY(open_end > 0);
		text.insert(open_end + 1,
					QStringLiteral("<trackbend terminal=\"1\" x=\"20\" y=\"-30\"/>"));

		const QString with_track = m_dir.filePath(QStringLiteral("with_track.qet"));
		QFile out(with_track);
		QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Text));
		out.write(text.toUtf8());
		out.close();

		const QString saved = resave(with_track);
		QVERIFY2(!saved.isEmpty(), "--resave failed");
		QDomDocument document;
		const QList<QDomElement> tracks = trackConductors(saved, document);
		QCOMPARE(tracks.size(), 1);
		const QDomElement wire = tracks.first();
		QCOMPARE(wire.attribute(QStringLiteral("routing")), QStringLiteral("track"));
		QCOMPARE(wire.attribute(QStringLiteral("corner_radius")), QStringLiteral("8"));
		const QDomNodeList bends = wire.elementsByTagName(QStringLiteral("trackbend"));
		QCOMPARE(bends.count(), 1);
		QCOMPARE(bends.at(0).toElement().attribute(QStringLiteral("x")), QStringLiteral("20"));
		QCOMPARE(bends.at(0).toElement().attribute(QStringLiteral("y")), QStringLiteral("-30"));
			// A track has no square segments to write
		QCOMPARE(wire.elementsByTagName(QStringLiteral("segment")).count(), 0);
	}

		/// DXF has the curve of a curved corner as an arc, not a square
		/// corner
	void curvedCornerInDxf()
	{
		const QString square = withTrack(QStringLiteral("0"));
		const QString curved = withTrack(QStringLiteral("8"));
		QVERIFY(!square.isEmpty() && !curved.isEmpty());
		QList<double> square_bulges, curved_bulges;
		const int square_vertices = wireVertices(square, &square_bulges);
		const int curved_vertices = wireVertices(curved, &curved_bulges);
		QVERIFY2(square_vertices > 0, "--export-dxf failed");
		QVERIFY(square_bulges.isEmpty());
			// The bend becomes the start and the end of one arc
		QVERIFY2(curved_vertices == square_vertices + 1,
				 qPrintable(QStringLiteral("%1 points square, %2 curved")
							.arg(square_vertices).arg(curved_vertices)));
		QCOMPARE(curved_bulges.size(), 1);
		QVERIFY(qAbs(curved_bulges.first()) > 0.01
				&& qAbs(curved_bulges.first()) < 1);
	}

		/// The bulge of an arc turns the way the wire does: a square
		/// corner turning clockwise on the folio is a quarter circle
		/// turning clockwise in DXF, whose y axis points up
	void dxfArcTurnsWithTheWire()
	{
		const QString curved = withTrack(QStringLiteral("8"));
		QList<QPair<QPointF, double>> points;
		QVERIFY(wireVertices(curved, nullptr, &points) > 0);
		int arc = -1;
		for (int i = 0 ; i < points.size() ; ++i)
			if (points.at(i).second != 0) arc = i;
		QVERIFY(arc > 0 && arc + 2 < points.size());
			// The straight parts before and after the arc, in DXF
		const QPointF before = points.at(arc).first - points.at(arc - 1).first;
		const QPointF after = points.at(arc + 2).first - points.at(arc + 1).first;
		const double cross = before.x() * after.y() - before.y() * after.x();
		const double bulge = points.at(arc).second;
			// Positive bulge: anticlockwise, a left turn with y up
		QVERIFY2((cross > 0) == (bulge > 0),
				 qPrintable(QStringLiteral("turn %1, bulge %2").arg(cross).arg(bulge)));
			// The arc turns as much as the straight parts do
		const double turn = qAcos(qBound(-1.0, (before.x() * after.x() + before.y() * after.y())
										 / (qHypot(before.x(), before.y())
											* qHypot(after.x(), after.y())), 1.0));
		QVERIFY2(qAbs(qAbs(bulge) - qTan(turn / 4)) < 1e-3,
				 qPrintable(QStringLiteral("turn %1, bulge %2").arg(turn).arg(bulge)));
	}
};

QTEST_GUILESS_MAIN(tst_trackwires)

#include "tst_trackwires.moc"

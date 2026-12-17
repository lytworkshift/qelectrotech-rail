/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 2 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "ElementsCollection/elementslocation.h"
#include "ElementsCollection/xmlelementcollection.h"
#include "conductorproperties.h"
#include "conductorsegment.h"
#include "diagram.h"
#include "diagramcommands.h"
#include "factory/elementfactory.h"
#include "qetapptest.h"
#include "qetgraphicsitem/conductor.h"
#include "qetgraphicsitem/element.h"
#include "qetgraphicsitem/terminal.h"
#include "QetGraphicsItemModeler/qetgraphicshandleritem.h"
#include "qetproject.h"
#include "undocommand/rotateselectioncommand.h"
#include "ui/conductorpropertieswidget.h"
#include "wirehops.h"
#include <QDomDocument>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QPushButton>
#include <QSignalSpy>
#include <QUndoStack>
#include <QtTest>

/**
	The handles of a track wire and of curved corners, dragged with the
	mouse: a bend made in the middle of a straight part, moved, taken away
	when dragged back in line, and the radius of the curves, each one undo
	step.
*/
class tst_trackwirehandles : public QObject
{
	Q_OBJECT

	QETProject *m_project = nullptr;
	Diagram *m_diagram = nullptr;
	Conductor *m_wire = nullptr;

	static Element *symbol(Diagram *diagram, const QPointF &pos)
	{
		auto *collection = diagram->project()->embeddedElementCollection();
		const QString name = QStringLiteral("test_simple");
		if (!collection->exist(QStringLiteral("import/%1.elmt").arg(name))) {
			QDomDocument definition;
			definition.setContent(
				QString(R"(<definition type="element" link_type="simple" uuid="%1" width="20" height="40" hotspot_x="10" hotspot_y="20">
<names><name lang="en">Test</name></names>
<description><line x1="0" y1="-10" x2="0" y2="10"/>
<terminal x="0" y="-20" orientation="n" uuid="%2"/><terminal x="0" y="20" orientation="s" uuid="%3"/>
</description></definition>)")
					.arg(QUuid::createUuid().toString(), QUuid::createUuid().toString(),
						 QUuid::createUuid().toString()));
			if (!collection->addElementDefinition(QStringLiteral("import"), name,
												  definition.documentElement()))
				return nullptr;
		}
		int state = 0;
		Element *element = ElementFactory::Instance()->createElement(
			ElementsLocation(QStringLiteral("embed://import/%1.elmt").arg(name),
							 diagram->project()),
			nullptr, &state);
		if (state || !element) return nullptr;
		diagram->addItem(element);
		element->setPos(pos);
		return element;
	}

	static Terminal *top(Element *element)
	{
		Terminal *found = element->terminals().value(0);
		for (Terminal *t : element->terminals())
			if (t->scenePos().y() < found->scenePos().y()) found = t;
		return found;
	}

	static Terminal *bottom(Element *element)
	{
		Terminal *found = element->terminals().value(0);
		for (Terminal *t : element->terminals())
			if (t->scenePos().y() > found->scenePos().y()) found = t;
		return found;
	}

		/// The terminal of a symbol placed at @p pos, pointing at 120
		/// degrees: down to the right, 30 degrees below the horizontal
	static Terminal *angledLeg(Diagram *diagram, const QPointF &pos)
	{
		auto *collection = diagram->project()->embeddedElementCollection();
		const QString name = QStringLiteral("test_angled");
		if (!collection->exist(QStringLiteral("import/%1.elmt").arg(name))) {
			QDomDocument definition;
			definition.setContent(QString(R"(<definition type="element" link_type="simple" uuid="%1" width="40" height="40" hotspot_x="20" hotspot_y="20">
<names><name lang="en">Angled</name></names>
<description><line x1="-10" y1="0" x2="10" y2="0"/>
<terminal x="10" y="5" orientation="e" angle="120" uuid="%2"/>
</description></definition>)").arg(QUuid::createUuid().toString(), QUuid::createUuid().toString()));
			if (!collection->addElementDefinition(QStringLiteral("import"), name,
												  definition.documentElement()))
				return nullptr;
		}
		int state = 0;
		Element *element = ElementFactory::Instance()->createElement(
			ElementsLocation(QStringLiteral("embed://import/%1.elmt").arg(name),
							 diagram->project()),
			nullptr, &state);
		if (state || !element) return nullptr;
		diagram->addItem(element);
		element->setPos(pos);
		return element->terminals().value(0);
	}

		/// Make @p wire a track
	static void makeTrack(Conductor *wire)
	{
		ConductorProperties properties = wire->properties();
		properties.m_routing = ConductorProperties::Routing::Track;
		wire->setProperties(properties);
	}

	static void mouse(QGraphicsScene *scene, QGraphicsItem *item, QEvent::Type type,
					  const QPointF &pos)
	{
		QGraphicsSceneMouseEvent event(type);
		event.setScenePos(pos);
		event.setPos(item->mapFromScene(pos));
		event.setButton(Qt::LeftButton);
		event.setButtons(type == QEvent::GraphicsSceneMouseRelease ? Qt::NoButton
																	 : Qt::LeftButton);
		scene->sendEvent(item, &event);
	}

		/// The handle of the wire standing at @p pos, in the scene
	QetGraphicsHandlerItem *handlerAt(const QPointF &pos) const
	{
		for (QGraphicsItem *item : m_diagram->items())
			if (auto *handler = dynamic_cast<QetGraphicsHandlerItem *>(item))
				if (handler->isVisible()
						&& QLineF(handler->scenePos(), pos).length() < 0.5)
					return handler;
		return nullptr;
	}

		/// Drag the handle at @p from to @p to, as the user does
	bool drag(const QPointF &from, const QPointF &to)
	{
		QetGraphicsHandlerItem *handler = handlerAt(from);
		if (!handler)
			return false;
		mouse(m_diagram, handler, QEvent::GraphicsSceneMousePress, from);
		mouse(m_diagram, handler, QEvent::GraphicsSceneMouseMove, to);
		mouse(m_diagram, handler, QEvent::GraphicsSceneMouseRelease, to);
		return true;
	}

	QPointF scene(const QPointF &local) const { return m_wire->mapToScene(local); }

		/// Every point of @p wire, in its own coordinates
	static QList<QPointF> pointsOf(const Conductor *wire)
	{
		QList<QPointF> points;
		const QList<ConductorSegment *> segments = wire->segmentsList();
		for (int i = 0 ; i < segments.size() ; ++i) {
			if (i == 0) points << segments.at(i)->firstPoint();
			points << segments.at(i)->secondPoint();
		}
		return points;
	}

	void setShape(ConductorProperties::Routing routing, qreal radius)
	{
		ConductorProperties properties = m_wire->properties();
		properties.m_routing = routing;
		properties.m_corner_radius = radius;
		m_wire->setProperties(properties);
	}

private slots:
	void initTestCase() { QETProject::setBackupEnabled(false); }

	void init()
	{
		m_project = new QETProject();
		m_diagram = m_project->addNewDiagram();
		Element *k1 = symbol(m_diagram, {100, 300});
		Element *k2 = symbol(m_diagram, {400, 100});
		QVERIFY(k1 && k2);
		m_wire = new Conductor(top(k1), top(k2));
		m_diagram->addItem(m_wire);
	}

	void cleanup()
	{
		delete m_project;
		m_project = nullptr;
	}

		//A square wire with no curve shows no handle of curves
	void squareWireLooksAsBefore()
	{
		m_wire->setSelected(true);
		QVERIFY(m_wire->cornerHandlerPoints().isEmpty());
		QVERIFY(!m_wire->isTrack());
	}

		//The handle in the middle of the straight track makes a bend
	void bendMadeMovedAndUndone()
	{
		setShape(ConductorProperties::Routing::Track, 0);
		m_wire->setSelected(true);
		QVERIFY(m_wire->trackBends().isEmpty());
		const QVector<QPointF> handles = m_wire->handlerPoints();
		QCOMPARE(handles.size(), 1);

		QUndoStack &stack = m_diagram->undoStack();
		const int steps = stack.count();
		const QPointF bend(400, 300);
		QVERIFY(drag(scene(handles.first()), bend));
		QCOMPARE(m_wire->trackBends().count(), 1);
		QCOMPARE(stack.count(), steps + 1);

			//The bend, then the middle of each of the two parts
		QCOMPARE(m_wire->handlerPoints().size(), 3);
		QCOMPARE(scene(m_wire->handlerPoints().first()), bend);

			//Moved again: one more step
		const QPointF moved(380, 280);
		QVERIFY(drag(bend, moved));
		QCOMPARE(scene(m_wire->handlerPoints().first()), moved);
		QCOMPARE(stack.count(), steps + 2);

		stack.undo();
		QCOMPARE(scene(m_wire->handlerPoints().first()), bend);
		stack.undo();
		QVERIFY(m_wire->trackBends().isEmpty());
		stack.redo();
		QCOMPARE(m_wire->trackBends().count(), 1);
	}

		//A bend dragged back on the line between its neighbours goes
	void bendInLineGoes()
	{
		setShape(ConductorProperties::Routing::Track, 0);
		m_wire->setSelected(true);
		const QPointF middle = scene(m_wire->handlerPoints().first());
		QVERIFY(drag(middle, QPointF(400, 300)));
		QCOMPARE(m_wire->trackBends().count(), 1);

		const QPointF start = m_wire->terminal1->dockConductor();
		const QPointF end = m_wire->terminal2->dockConductor();
			//On the grid and on the line from one end to the other
		const QPointF on_line = start + (end - start) * 0.5;
		QVERIFY(drag(QPointF(400, 300), on_line));
		QVERIFY(m_wire->trackBends().isEmpty());
	}

		//A release with no press first changes nothing
	void releaseAloneChangesNothing()
	{
		setShape(ConductorProperties::Routing::Track, 0);
		m_wire->setSelected(true);
		QVERIFY(drag(scene(m_wire->handlerPoints().first()), QPointF(400, 300)));
		const int steps = m_diagram->undoStack().count();
		QetGraphicsHandlerItem *handler = handlerAt(QPointF(400, 300));
		QVERIFY(handler);
		mouse(m_diagram, handler, QEvent::GraphicsSceneMouseRelease, QPointF(400, 300));
		QCOMPARE(m_diagram->undoStack().count(), steps);
		QCOMPARE(m_wire->trackBends().count(), 1);
	}

		//The handle inside a corner gives the curves their radius
	void cornerDragsAreUndoneOneByOne()
	{
			//Square, the path runs through the corners themselves
		QVector<QPointF> vertices;
		const QPainterPath square = m_wire->path();
		for (int i = 0; i < square.elementCount(); ++i)
			vertices << scene(square.elementAt(i));

		setShape(ConductorProperties::Routing::Orthogonal, 10);
		m_wire->setSelected(true);
		QVector<QPointF> corners = m_wire->cornerHandlerPoints();
		QVERIFY(!corners.isEmpty());
		QPointF from = scene(corners.first());
		QPointF corner = vertices.first();
		for (const QPointF &p : vertices)
			if (QLineF(p, from).length() < QLineF(corner, from).length())
				corner = p;
			//Further into the corner, the curve is wider
		const QPointF inward = from - corner;

		QUndoStack &stack = m_diagram->undoStack();
		const int steps = stack.count();
		QVERIFY(drag(from, from + inward));
		const qreal first = m_wire->properties().m_corner_radius;
		QVERIFY(first > 10);
		QCOMPARE(stack.count(), steps + 1);

		from = scene(m_wire->cornerHandlerPoints().first());
		QVERIFY(drag(from, from + inward));
		const qreal second = m_wire->properties().m_corner_radius;
		QVERIFY(second > first);
		QCOMPARE(stack.count(), steps + 2);

		stack.undo();
		QCOMPARE(m_wire->properties().m_corner_radius, first);
		stack.undo();
		QCOMPARE(m_wire->properties().m_corner_radius, 10.0);
	}

		//A click on a handle that makes no change makes no undo step, even
		//after a symbol moved so that a bend is nearer the other terminal
	void clickWithoutMoveMakesNoStep()
	{
		setShape(ConductorProperties::Routing::Track, 0);
		m_wire->setSelected(true);
		QVERIFY(drag(scene(m_wire->handlerPoints().first()), QPointF(150, 250)));
		QCOMPARE(m_wire->trackBends().count(), 1);
		QCOMPARE(m_wire->trackBends().bends().first().terminal, 1);

		Element *far = m_wire->terminal2->parentElement();
		far->setPos(far->pos() + QPointF(-220, 160));
		m_wire->terminal2->updateConductor();
		const QPointF bend = scene(m_wire->handlerPoints().first());
		QVERIFY(QLineF(bend, QPointF(150, 250)).length() < 1e-6);

		QUndoStack &stack = m_diagram->undoStack();
		const int steps = stack.count();
			//Pressed and released, with no move between: a move would put
			//a new bend on the grid, out of line
		const QVector<QPointF> handles = m_wire->handlerPoints();
		for (const QPointF &handle : handles) {
			QetGraphicsHandlerItem *handler = handlerAt(scene(handle));
			QVERIFY(handler);
			mouse(m_diagram, handler, QEvent::GraphicsSceneMousePress, scene(handle));
			mouse(m_diagram, handler, QEvent::GraphicsSceneMouseRelease, scene(handle));
		}
		QCOMPARE(stack.count(), steps);
		QCOMPARE(m_wire->trackBends().count(), 1);
	}

		//The bends near a symbol go round with it when it is turned or
		//mirrored, and come back when it is put back; those near the
		//other end stay
	void bendsTurnWithTheirSymbol()
	{
		setShape(ConductorProperties::Routing::Track, 0);
		const QPointF near_offset(30, -40), far_offset(-50, 20);
		m_wire->setTrackBends(TrackBends({TrackBends::Bend{1, near_offset},
										  TrackBends::Bend{2, far_offset}}));
		Element *turned = m_wire->terminal1->parentElement();
		const auto offset = [this](int i) {
			return m_wire->trackBends().bends().at(i).offset;
		};
		const auto close = [](const QPointF &a, const QPointF &b) {
			return QLineF(a, b).length() < 1e-6;
		};
			//What the symbol does to a direction, as Qt draws it
		const auto turn = [turned]() {
			const QTransform t = turned->sceneTransform();
			return QTransform(t.m11(), t.m12(), t.m21(), t.m22(), 0, 0);
		};

		turned->setRotation(90);
		QVERIFY(close(offset(0), QPointF(40, 30)));
		QVERIFY(close(offset(1), far_offset));
			//The wire is drawn through the turned bend
		const QPointF bend = m_wire->terminal1->dockConductor() + offset(0);
		bool drawn = false;
		for (const QPointF &point : pointsOf(m_wire))
			drawn = drawn || close(m_wire->mapToScene(point), bend);
		QVERIFY(drawn);

		const QTransform before = turn();
		turned->setHorizontalMirror(true);
		QVERIFY(close(offset(0),
					  (before.inverted() * turn()).map(QPointF(40, 30))));
		QVERIFY(close(offset(1), far_offset));

		turned->setHorizontalMirror(false);
		turned->setRotation(0);
		QVERIFY(close(offset(0), near_offset));
		QVERIFY(close(offset(1), far_offset));
	}

		//Both symbols and the track turned as a group: the track keeps
		//its shape, turned as one piece, and undo puts it back
	void trackTurnsWithTheGroup()
	{
		setShape(ConductorProperties::Routing::Track, 0);
		m_wire->setTrackBends(TrackBends({TrackBends::Bend{1, QPointF(60, -40)},
										  TrackBends::Bend{2, QPointF(-80, 30)}}));
		const auto drawn = [this]() {
			QList<QPointF> points;
			for (const QPointF &point : pointsOf(m_wire))
				points << m_wire->mapToScene(point);
			return points;
		};
		const QList<QPointF> before = drawn();
		m_wire->setSelected(true);
		m_wire->terminal1->parentElement()->setSelected(true);
		m_wire->terminal2->parentElement()->setSelected(true);

		QUndoStack &stack = m_diagram->undoStack();
		stack.push(new RotateSelectionCommand(m_diagram, 90, nullptr, true));
		const QList<QPointF> after = drawn();
		QCOMPARE(after.size(), before.size());
		const QTransform quarter = QTransform().rotate(90);
		for (int i = 1 ; i < before.size() ; ++i)
			QVERIFY(QLineF(after.at(i) - after.first(),
						   quarter.map(before.at(i) - before.first())).length()
					< 1e-6);

		stack.undo();
		const QList<QPointF> back = drawn();
		QCOMPARE(back.size(), before.size());
		for (int i = 0 ; i < before.size() ; ++i)
			QVERIFY(QLineF(back.at(i), before.at(i)).length() < 1e-6);
	}

		//A terminal at an angle knows the dock it saved, though that is
		//written with six digits: it is not taken for a moved terminal
	void angledTerminalKnowsItsSavedDock()
	{
		Terminal *leg = angledLeg(m_diagram, {100, 100});
		QVERIFY(leg);
		QDomDocument document;
		QDomElement saved = leg->toXml(document);
		QVERIFY(leg->fromXml(saved));
	}

		//A curve handle placed at one zoom and grabbed at another keeps
		//the radius until the mouse moves
	void curveHandleSteadyAfterAZoom()
	{
		QGraphicsView view(m_diagram);
		setShape(ConductorProperties::Routing::Orthogonal, 10);
		m_wire->setSelected(true);
		const QPointF from = scene(m_wire->cornerHandlerPoints().first());
		view.scale(4, 4);

		QUndoStack &stack = m_diagram->undoStack();
		const int steps = stack.count();
		QVERIFY(drag(from, from));
		QCOMPARE(m_wire->properties().m_corner_radius, 10.0);
		QCOMPARE(stack.count(), steps);
	}

		//A track leaves a terminal with an angle along that angle, then
		//turns freely; the lead has no handle and is never a bend
	void trackLeavesAnAngledTerminalAlongIt()
	{
		Terminal *leg = angledLeg(m_diagram, {100, 100});
		QVERIFY(leg);
		Element *turnout = leg->parentElement();
			//120 degrees clockwise from north: down to the right, 30
			//degrees below the horizontal
		const QPointF out = leg->angleDirection();
		QVERIFY(qAbs(out.x() - qSin(qDegreesToRadians(120.0))) < 1e-6);
		QVERIFY(qAbs(out.y() + qCos(qDegreesToRadians(120.0))) < 1e-6);
		QVERIFY(m_wire->terminal1->angleDirection().isNull());

		auto *track = new Conductor(leg, m_wire->terminal2);
		m_diagram->addItem(track);
		makeTrack(track);

		const QList<QPointF> points = pointsOf(track);
		QCOMPARE(points.size(), 3);
		const QPointF dock = leg->dockConductor();
		QCOMPARE(track->mapToScene(points.at(0)), dock);
		const QPointF lead = track->mapToScene(points.at(1)) - dock;
		QVERIFY(qAbs(QLineF(QPointF(), lead).length() - Conductor::track_lead) < 1e-6);
		QVERIFY(QLineF(lead, out * Conductor::track_lead).length() < 1e-6);
		QCOMPARE(track->mapToScene(points.at(2)), m_wire->terminal2->dockConductor());

			//One straight part to bend, in the middle of the free part
		track->setSelected(true);
		QCOMPARE(track->handlerPoints().size(), 1);
		QVERIFY(track->trackBends().isEmpty());
		const QPointF free_start = dock + out * Conductor::track_lead;
		const QPointF middle = (free_start + m_wire->terminal2->dockConductor()) / 2;
		QVERIFY(QLineF(track->mapToScene(track->handlerPoints().first()), middle).length() < 1e-6);

			//Turned with the element, the lead turns too
		turnout->setRotation(90);
		leg->updateConductor();
		const QPointF turned = leg->angleDirection();
		QVERIFY(qAbs(turned.x() + out.y()) < 1e-6 && qAbs(turned.y() - out.x()) < 1e-6);
		const QList<QPointF> after = pointsOf(track);
		QVERIFY(QLineF(track->mapToScene(after.at(1)) - leg->dockConductor(),
					   turned * Conductor::track_lead).length() < 1e-6);
	}

		//A lead is left out where the wire would turn back on it: next
		//to a close terminal, or to a bend near the terminal
	void leadLeftOutNearTheNextPoint()
	{
		Terminal *leg = angledLeg(m_diagram, {100, 100});
		QVERIFY(leg);
		const QPointF dock = leg->dockConductor();
		Element *other = symbol(m_diagram, {0, 0});
		QVERIFY(other);
		Terminal *end = top(other);
		const auto putEndAt = [&](const QPointF &target) {
			other->setPos(other->pos() + target - end->dockConductor());
			end->updateConductor();
		};
		putEndAt(dock + QPointF(12, 5));
		auto *track = new Conductor(leg, end);
		m_diagram->addItem(track);
		makeTrack(track);
		QCOMPARE(pointsOf(track).size(), 2);

			//Far enough, the lead is back
		putEndAt(dock + QPointF(100, 60));
		QCOMPARE(pointsOf(track).size(), 3);

			//A bend one lead from the terminal: no lead before it
		const QPointF start = track->mapFromScene(dock);
		track->setTrackBends(TrackBends({{1, QPointF(8, 8)}}));
		QList<QPointF> points = pointsOf(track);
		QCOMPARE(points.size(), 3);
		QCOMPARE(points.at(1), start + QPointF(8, 8));
		track->setTrackBends(TrackBends({{1, QPointF(40, 40)}}));
		QCOMPARE(pointsOf(track).size(), 4);
	}

		//A track never hops: two tracks cross plainly, and a square wire
		//crossing a track hops over it in either mode
	void tracksNeverHop()
	{
		setShape(ConductorProperties::Routing::Track, 0);
			//A straight wire down x = 250, crossing the track
		Element *above = symbol(m_diagram, {250, 0});
		Element *below = symbol(m_diagram, {250, 400});
		QVERIFY(above && below);
		auto *cable = new Conductor(bottom(above), top(below));
		m_diagram->addItem(cable);
		for (const QPointF &point : pointsOf(cable))
			QVERIFY2(qAbs(cable->mapToScene(point).x() - 250) < 1e-6,
					 qPrintable(QStringLiteral("%1, %2").arg(cable->mapToScene(point).x())
								.arg(cable->mapToScene(point).y())));

		for (WireHops::Mode mode : {WireHops::Mode::Horizontal,
									WireHops::Mode::Vertical}) {
			m_project->setWireHops(mode);
			QCOMPARE(m_wire->paintedPath(), m_wire->path());
			QVERIFY(cable->paintedPath() != cable->path());
		}

			//The vertical wire a track, crossed by the top of a square wire
		makeTrack(cable);
		QCOMPARE(m_wire->paintedPath(), m_wire->path());
		QCOMPARE(cable->paintedPath(), cable->path());
		setShape(ConductorProperties::Routing::Orthogonal, 0);
		for (WireHops::Mode mode : {WireHops::Mode::Horizontal,
									WireHops::Mode::Vertical}) {
			m_project->setWireHops(mode);
			QCOMPARE(cable->paintedPath(), cable->path());
			QVERIFY(m_wire->paintedPath() != m_wire->path());
		}
	}

		//A square wire hops over a track where the track bends on it
	void hopOnTheBendOfATrack()
	{
		setShape(ConductorProperties::Routing::Track, 0);
		Element *above = symbol(m_diagram, {250, 0});
		Element *below = symbol(m_diagram, {250, 400});
		QVERIFY(above && below);
		auto *cable = new Conductor(bottom(above), top(below));
		m_diagram->addItem(cable);
		m_wire->setSelected(true);
		QVERIFY(drag(scene(m_wire->handlerPoints().first()), QPointF(250, 200)));
		QCOMPARE(m_wire->trackBends().count(), 1);
		QVERIFY(QLineF(scene(m_wire->handlerPoints().first()),
					   QPointF(250, 200)).length() < 1e-6);

		m_project->setWireHops(WireHops::Mode::Horizontal);
		QCOMPARE(m_wire->paintedPath(), m_wire->path());
		const QRectF hopped = cable->mapRectToScene(cable->paintedPath().boundingRect());
		QVERIFY2(hopped.right() > 250 + WireHops::radius - 0.01,
				 qPrintable(QString::number(hopped.right())));
	}

		//A wire crossing the curve of a track hops where the curve is
		//drawn, not at the corner the curve cuts
	void hopOnTheCurveOfATrack()
	{
		setShape(ConductorProperties::Routing::Track, 40);
		m_wire->setSelected(true);
			//An L: up from (100, 280), then right to (400, 80)
		QVERIFY(drag(scene(m_wire->handlerPoints().first()), QPointF(100, 80)));
		QCOMPARE(m_wire->trackBends().count(), 1);
		m_wire->setSelected(false);

			//Where the curve of the track crosses x = 110
		const QPainterPath curve = m_wire->mapToScene(m_wire->path());
		qreal curve_y = 0, nearest = -1;
		for (int i = 0 ; i <= 2000 ; ++i) {
			const QPointF point = curve.pointAtPercent(i / 2000.0);
			if (point.y() < 200
				&& (nearest < 0 || qAbs(point.x() - 110) < nearest)) {
				nearest = qAbs(point.x() - 110);
				curve_y = point.y();
			}
		}
		QVERIFY2(curve_y > 85, qPrintable(QString::number(curve_y)));

		Element *above = symbol(m_diagram, {110, 0});
		Element *below = symbol(m_diagram, {110, 400});
		QVERIFY(above && below);
		auto *cable = new Conductor(bottom(above), top(below));
		m_diagram->addItem(cable);
		m_project->setWireHops(WireHops::Mode::Horizontal);

			//The hop bulges right of the cable: find its top
		const QPainterPath hopped = cable->mapToScene(cable->paintedPath());
		QPointF top_of_hop(0, 0);
		for (int i = 0 ; i <= 4000 ; ++i) {
			const QPointF point = hopped.pointAtPercent(i / 4000.0);
			if (point.x() > top_of_hop.x())
				top_of_hop = point;
		}
		QVERIFY2(top_of_hop.x() > 110 + WireHops::radius - 0.05,
				 qPrintable(QString::number(top_of_hop.x())));
		QVERIFY2(qAbs(top_of_hop.y() - curve_y) < 1,
				 qPrintable(QStringLiteral("hop at %1, curve at %2")
							.arg(top_of_hop.y()).arg(curve_y)));
	}

		//A track draws no junction dot and makes none on another wire
		//of the same potential
	void trackMakesNoJunctionDot()
	{
		setShape(ConductorProperties::Routing::Track, 0);
		Element *k3 = symbol(m_diagram, {300, 300});
		QVERIFY(k3);
		auto *branch = new Conductor(m_wire->terminal1, top(k3));
		m_diagram->addItem(branch);
		QVERIFY(branch->junctions().isEmpty());

		m_wire->setSelected(true);
		QVERIFY(drag(scene(m_wire->handlerPoints().first()), QPointF(200, 270)));
		QVERIFY(m_wire->junctions().isEmpty());
		QVERIFY(branch->junctions().isEmpty());
	}

		//On a sharp bend, a handle's width of space stays between the
		//handle of the bend and the handle of its curve
	void curveHandleClearOfASharpBend()
	{
		setShape(ConductorProperties::Routing::Track, 0);
		m_wire->setSelected(true);
			//From about (100, 280) to (400, 80): a bend at (700, 80),
			//past the end, makes a V of about 18 degrees
		QVERIFY(drag(scene(m_wire->handlerPoints().first()), QPointF(700, 80)));
		QCOMPARE(m_wire->trackBends().count(), 1);
		const QPointF bend = scene(m_wire->handlerPoints().first());
		QVector<QPointF> corners = m_wire->cornerHandlerPoints();
		QVERIFY(!corners.isEmpty());
		qreal nearest = -1;
		for (const QPointF &corner : corners) {
			const qreal d = QLineF(scene(corner), bend).length();
			if (nearest < 0 || d < nearest) nearest = d;
		}
			//Handles 10 wide, so 20 between their centres
		QVERIFY2(nearest >= 20 - 1e-6, qPrintable(QString::number(nearest)));
	}

		//Reset conductors takes the bends away, one undo step
	void resetTakesTheBendsAway()
	{
		setShape(ConductorProperties::Routing::Track, 0);
		m_wire->setSelected(true);
		QVERIFY(drag(scene(m_wire->handlerPoints().first()), QPointF(400, 300)));
		const TrackBends bent = m_wire->trackBends();
		QCOMPARE(bent.count(), 1);

		QUndoStack &stack = m_diagram->undoStack();
		const int steps = stack.count();
		QHash<Conductor *, ConductorProfilesGroup> reset;
		reset.insert(m_wire, m_wire->profiles());
		stack.push(new ResetConductorCommand(reset));
		QVERIFY(m_wire->trackBends().isEmpty());
		QVERIFY(m_wire->isTrack());
		QCOMPARE(stack.count(), steps + 1);

		stack.undo();
		QCOMPARE(m_wire->trackBends(), bent);
		stack.redo();
		QVERIFY(m_wire->trackBends().isEmpty());
	}

		//The track style button fills the fields, in one go
	void trackStyleFillsTheFields()
	{
		ConductorPropertiesWidget widget(ConductorProperties{});
		QSignalSpy picked(&widget, &ConductorPropertiesWidget::trackStylePicked);
		QCOMPARE(int(widget.properties().m_routing),
				 int(ConductorProperties::Routing::Orthogonal));
		QPushButton *button = nullptr;
		for (QPushButton *b : widget.findChildren<QPushButton *>())
			if (b->text() == QStringLiteral("Track style")) button = b;
		QVERIFY(button);
		button->click();
		QCOMPARE(picked.count(), 1);
		const ConductorProperties shown = widget.properties();
		QCOMPARE(int(shown.m_routing), int(ConductorProperties::Routing::Track));
		QCOMPARE(shown.m_corner_radius,
				 ConductorPropertiesWidget::trackStyleCornerRadius);
		QCOMPARE(shown.cond_size, ConductorPropertiesWidget::trackStyleLineSize);
	}

		//Read back in a project whose new wires are tracks too, a track
		//still runs through its bends
	void trackComesBackWhenNewWiresAreTracks()
	{
		setShape(ConductorProperties::Routing::Track, 40);
		m_wire->setSelected(true);
		QVERIFY(drag(scene(m_wire->handlerPoints().first()), QPointF(400, 300)));
		const QPainterPath drawn = m_wire->path();
		QDomDocument document;
		QHash<Terminal *, int> table;
		const QDomElement saved = m_wire->toXml(document, table);

		m_diagram->defaultConductorProperties = m_wire->properties();
		auto *read = new Conductor(m_wire->terminal1, m_wire->terminal2);
		m_diagram->addItem(read);
		QVERIFY(read->isTrack());
		QDomElement element = saved;
		QVERIFY(read->fromXml(element));
		QCOMPARE(read->trackBends(), m_wire->trackBends());
		QCOMPARE(read->path(), drawn);
	}

		//Saved and read back, a track keeps its bends and draws the same
	void trackComesBackFromXml()
	{
		setShape(ConductorProperties::Routing::Track, 8);
		m_wire->setSelected(true);
		QVERIFY(drag(scene(m_wire->handlerPoints().first()), QPointF(400, 300)));
		const QPainterPath drawn = m_wire->path();

		QDomDocument document;
		QHash<Terminal *, int> table;
		const QDomElement saved = m_wire->toXml(document, table);
		QCOMPARE(saved.elementsByTagName(QStringLiteral("segment")).size(), 0);
		QCOMPARE(saved.elementsByTagName(QStringLiteral("trackbend")).size(), 1);

		auto *read = new Conductor(m_wire->terminal1, m_wire->terminal2);
		m_diagram->addItem(read);
		QDomElement element = saved;
		QVERIFY(read->fromXml(element));
		QVERIFY(read->isTrack());
		QCOMPARE(read->trackBends(), m_wire->trackBends());
		QCOMPARE(read->path(), drawn);
	}
};

QET_APP_TEST_MAIN(tst_trackwirehandles)
#include "tst_trackwirehandles.moc"

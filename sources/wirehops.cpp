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
// SPDX-License-Identifier: GPL-2.0-or-later
#include "wirehops.h"

#include "wirecorners.h"

#include <QHash>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace {
		//Coordinates closer than this are the same; points are on a grid
	constexpr qreal tolerance = 0.01;

	bool isHorizontal(const QPointF &a, const QPointF &b) {
		return qAbs(a.y() - b.y()) < tolerance && qAbs(a.x() - b.x()) >= tolerance;
	}

	bool isVertical(const QPointF &a, const QPointF &b) {
		return qAbs(a.x() - b.x()) < tolerance && qAbs(a.y() - b.y()) >= tolerance;
	}

		//True if @a value is strictly between @a a and @a b, by more than @a margin
	bool strictlyBetween(qreal value, qreal a, qreal b, qreal margin) {
		return value > qMin(a, b) + margin && value < qMax(a, b) - margin;
	}

		//True if the segment @a a - @a b clearly runs at a slant, as the
		//segments of a track wire do. A segment off its axis by less than
		//half a unit is never taken for one, so square wires stay as they are.
	bool isSlanted(const QPointF &a, const QPointF &b) {
		return qAbs(a.x() - b.x()) >= 0.5 && qAbs(a.y() - b.y()) >= 0.5;
	}

		//How far the segment @a a - @a b is from the direction of the wires
		//that hop: 0 when it runs along it, 1 when it is square to it
	qreal offAxis(const QPointF &a, const QPointF &b, bool horizontal) {
		const QLineF line(a, b);
		return horizontal ? qAbs(line.dy()) / line.length()
						  : qAbs(line.dx()) / line.length();
	}

		//True if, where the segments @a a - @a b and @a c - @a d cross, the
		//first one hops: the one nearer the direction of the hopping wires.
		//Of two equally slanted segments, the one rising to the right hops,
		//so exactly one of them does.
	bool hopsOver(const QPointF &a, const QPointF &b,
				  const QPointF &c, const QPointF &d, bool horizontal)
	{
		const qreal mine = offAxis(a, b, horizontal);
		const qreal theirs = offAxis(c, d, horizontal);
		if (qAbs(mine - theirs) > 1e-9) {
			return mine < theirs;
		}
		const QLineF me(a, b), them(c, d);
		return me.dx() * me.dy() < 0 && them.dx() * them.dy() > 0;
	}

		//True if the segments @a a - @a b and @a c - @a d cross at less
		//than WireHops::min_angle
	bool shallow(const QPointF &a, const QPointF &b,
				 const QPointF &c, const QPointF &d)
	{
		const qreal angle = QLineF(a, b).angleTo(QLineF(c, d));
		const qreal acute = qMin(std::fmod(angle, 180.0),
								 180.0 - std::fmod(angle, 180.0));
		return acute < WireHops::min_angle;
	}

		//True if @a point lies on the segment @a a - @a b, farther than
		//@a margin from both of its ends
	bool insideSegment(const QPointF &point, const QPointF &a,
					   const QPointF &b, qreal margin)
	{
		const QLineF line(a, b);
		const qreal length = line.length();
		if (length <= 2 * margin) {
			return false;
		}
		const QPointF unit = (b - a) / length;
		const QPointF offset = point - a;
		const qreal along = offset.x() * unit.x() + offset.y() * unit.y();
		const qreal across = offset.x() * unit.y() - offset.y() * unit.x();
		return qAbs(across) < tolerance && along > margin
				&& along < length - margin;
	}

		//The hops of @a hops lying on the segment @a a - @a b, ordered from @a a
	QList<QPointF> hopsOnSegment(const QPointF &a, const QPointF &b,
								 const QList<QPointF> &hops, bool horizontal)
	{
		QList<QPointF> on_segment;
		const bool slanted = isSlanted(a, b)
				|| (horizontal ? isVertical(a, b) : isHorizontal(a, b));
		for (const QPointF &hop : hops)
		{
			if (slanted
				? insideSegment(hop, a, b, 0)
				: horizontal
				? (qAbs(hop.y() - a.y()) < tolerance && strictlyBetween(hop.x(), a.x(), b.x(), 0))
				: (qAbs(hop.x() - a.x()) < tolerance && strictlyBetween(hop.y(), a.y(), b.y(), 0)))
			{
				on_segment.append(hop);
			}
		}
		std::sort(on_segment.begin(), on_segment.end(), [&a](const QPointF &p, const QPointF &q) {
			return QLineF(a, p).length() < QLineF(a, q).length();
		});
		return on_segment;
	}
}

/**
	@brief WireHops::straightened
	@return @a wire without the points where it runs straight on, nor
	repeated points: a square wire keeps such points where the short
	parts out of its terminals end, and a crossing there would lie at
	the end of two segments and hop on neither
*/
QVector<QPointF> WireHops::straightened(const QVector<QPointF> &wire)
{
	QVector<QPointF> points;
	for (const QPointF &point : wire)
	{
		if (!points.isEmpty() && QLineF(points.last(), point).length() < tolerance) {
			continue;
		}
		if (points.size() >= 2)
		{
			const QPointF a = points.last() - points.at(points.size() - 2);
			const QPointF b = point - points.last();
			const qreal cross = a.x() * b.y() - a.y() * b.x();
			if (qAbs(cross) < tolerance * QLineF(QPointF(), a).length()
				&& QPointF::dotProduct(a, b) > 0) {
				points.removeLast();
			}
		}
		points.append(point);
	}
	return points;
}

/**
	@brief WireHops::toString
	@return the value written in the project file for @a mode
*/
QString WireHops::toString(Mode mode)
{
	switch (mode) {
		case Mode::Horizontal: return QStringLiteral("horizontal");
		case Mode::Vertical:   return QStringLiteral("vertical");
		case Mode::None:       break;
	}
	return QStringLiteral("none");
}

/**
	@brief WireHops::fromString
	@return the mode written as @a string in a project file,
	Mode::None for anything else, so an unknown value draws no hop.
*/
WireHops::Mode WireHops::fromString(const QString &string)
{
	if (string == QLatin1String("horizontal")) return Mode::Horizontal;
	if (string == QLatin1String("vertical"))   return Mode::Vertical;
	return Mode::None;
}

namespace {
		//The crossings of WireHops::crossings(), on the points of
		//@a wire as they are
	QList<QPointF> crossingsOf(const QVector<QPointF> &wire,
							   const QList<QVector<QPointF>> &others,
							   const QList<QVector<QPointF>> &under,
							   bool horizontal)
	{
		using WireHops::radius;
		QList<QPointF> hops;
		for (int i = 0 ; i < wire.size() - 1 ; ++i)
		{
			const QPointF a = wire.at(i);
			const QPointF b = wire.at(i + 1);
			const bool along = horizontal ? isHorizontal(a, b) : isVertical(a, b);
			const bool slanted = isSlanted(a, b);

			QList<QPointF> on_segment;
			for (const auto &other : under)
			{
				for (int j = 0 ; j < other.size() - 1 ; ++j)
				{
					const QPointF c = other.at(j);
					const QPointF d = other.at(j + 1);
						//A track bending on this segment and going on to its
						//other side crosses it at the bend
					if (j > 0)
					{
						const QPointF p = other.at(j - 1);
						const QLineF line(a, b);
						const auto side = [&line](const QPointF &q) {
							const QPointF r = q - line.p1();
							return (line.dx() * r.y() - line.dy() * r.x())
									/ qMax(line.length(), tolerance);
						};
						if (side(p) * side(d) < 0
							&& qAbs(side(p)) >= tolerance && qAbs(side(d)) >= tolerance
							&& qAbs(side(c)) < tolerance
							&& !shallow(a, b, p, c) && !shallow(a, b, c, d)
							&& insideSegment(c, a, b, radius)) {
							on_segment.append(c);
							continue;
						}
					}
					QPointF crossing;
					if (QLineF(a, b).length() >= tolerance
						&& QLineF(c, d).length() >= tolerance
						&& !shallow(a, b, c, d)
						&& QLineF(a, b).intersects(QLineF(c, d), &crossing)
							== QLineF::BoundedIntersection
						&& insideSegment(crossing, a, b, radius)
						&& insideSegment(crossing, c, d, tolerance)) {
						on_segment.append(crossing);
					}
				}
			}

				//Segments across the mode hop over tracks only
			static const QList<QVector<QPointF>> none;
			for (const auto &other : along || slanted ? others : none)
			{
				for (int j = 0 ; j < other.size() - 1 ; ++j)
				{
					const QPointF c = other.at(j);
					const QPointF d = other.at(j + 1);
					const bool square = along && (horizontal ? isVertical(c, d)
															 : isHorizontal(c, d));
					if (!square)
					{
							//A slanted segment on either side (track wires)
						if (!(slanted || isSlanted(c, d))
							|| shallow(a, b, c, d)
							|| !hopsOver(a, b, c, d, horizontal)) {
							continue;
						}
						QPointF crossing;
						if (QLineF(a, b).intersects(QLineF(c, d), &crossing)
								!= QLineF::BoundedIntersection
							|| !insideSegment(crossing, a, b, radius)
							|| !insideSegment(crossing, c, d, tolerance)) {
							continue;
						}
						on_segment.append(crossing);
						continue;
					}

					const QPointF crossing = horizontal ? QPointF(c.x(), a.y())
														: QPointF(a.x(), c.y());
					const bool inside_wire = horizontal
							? strictlyBetween(crossing.x(), a.x(), b.x(), radius)
							: strictlyBetween(crossing.y(), a.y(), b.y(), radius);
					const bool inside_other = horizontal
							? strictlyBetween(crossing.y(), c.y(), d.y(), tolerance)
							: strictlyBetween(crossing.x(), c.x(), d.x(), tolerance);
					if (inside_wire && inside_other) {
						on_segment.append(crossing);
					}
				}
			}

			std::sort(on_segment.begin(), on_segment.end(), [&a](const QPointF &p, const QPointF &q) {
				return QLineF(a, p).length() < QLineF(a, q).length();
			});
			for (const QPointF &crossing : std::as_const(on_segment))
			{
				if (!hops.isEmpty()
					&& QLineF(hops.last(), crossing).length() < 2 * radius + tolerance) {
					continue;
				}
				hops.append(crossing);
			}
		}
		return hops;
	}
}

/**
	@brief WireHops::crossings
	@param wire : the points of the wire, in scene coordinates
	@param others : the points of every other wire that may cross it,
	in scene coordinates
	@param mode : which wire of a crossing hops
	@param under : the points of the wires @a wire always hops over, on
	any of its segments and whatever the mode, in scene coordinates: the
	tracks a square wire crosses
	@return the points where @a wire hops, in the order of @a wire.

	A crossing is kept only if it lies strictly inside the segment of the
	other wire (a wire ending or bending on this one is a junction, not a
	crossing) and at least one hop radius from the ends of this wire's
	segment, so the arc fits. A slanted crossing at less than min_angle
	does not hop. Of two crossings closer than one arc width, only the
	first hops.
*/

QList<QPointF> WireHops::crossings(const QVector<QPointF> &wire,
								   const QList<QVector<QPointF>> &others,
								   Mode mode,
								   const QList<QVector<QPointF>> &under)
{
	if (mode == Mode::None || wire.size() < 2) {
		return {};
	}
	const bool horizontal = mode == Mode::Horizontal;
	const QList<QPointF> hops = crossingsOf(wire, others, {}, horizontal);
	if (under.isEmpty()) {
		return hops;
	}

		//Over a track, the wire runs straight through its own points in
		//line, so a crossing on one of them hops too; over other wires it
		//hops as it always has. Both in the order of the wire, a hop's
		//width apart.
	const QVector<QPointF> straight = straightened(wire);
	QList<QPointF> all = hops + crossingsOf(straight, {}, under, horizontal);
	const auto along = [&straight](const QPointF &point) {
		qreal length = 0;
		for (int i = 0 ; i < straight.size() - 1 ; ++i)
		{
			const QLineF segment(straight.at(i), straight.at(i + 1));
			if (insideSegment(point, segment.p1(), segment.p2(), 0)
				|| QLineF(segment.p1(), point).length() < tolerance) {
				return length + QLineF(segment.p1(), point).length();
			}
			length += segment.length();
		}
		return length;
	};
	std::stable_sort(all.begin(), all.end(), [&along](const QPointF &p, const QPointF &q) {
		return along(p) < along(q);
	});
	QList<QPointF> spaced;
	for (const QPointF &crossing : std::as_const(all))
	{
		if (!spaced.isEmpty()
			&& QLineF(spaced.last(), crossing).length() < 2 * radius + tolerance) {
			continue;
		}
		spaced.append(crossing);
	}
	return spaced;
}

/**
	@brief WireHops::path
	@param wire : the points of the wire
	@param hops : the points where the wire hops, from WireHops::crossings,
	in the same coordinates as @a wire
	@param mode : which wire of a crossing hops
	@param corner_radius : the radius of the wire's corners
	(@see WireCorners), 0 for square corners
	@return the path of the wire, with a half circle at each hop: above a
	horizontal wire, right of a vertical one. With no hop, the same path
	as the plain wire. A hop that falls on the curve of a corner is not
	drawn.
*/
QPainterPath WireHops::path(const QVector<QPointF> &points,
							const QList<QPointF> &hops,
							Mode mode,
							qreal corner_radius)
{
	QPainterPath path;
	if (points.isEmpty()) {
		return path;
	}
	const bool rounded = corner_radius > 0;
	const QVector<QPointF> wire = rounded ? WireCorners::simplified(points)
										  : points;
		//The corner drawn at each point of the wire, if any
	QHash<int, WireCorners::Corner> corners;
	if (rounded) {
		for (const auto &corner : WireCorners::corners(wire, corner_radius)) {
			corners.insert(corner.index, corner);
		}
	}

	const bool horizontal = mode == Mode::Horizontal;
	path.moveTo(wire.first());
	for (int i = 0 ; i < wire.size() - 1 ; ++i)
	{
		const QPointF a = corners.contains(i) ? corners.value(i).out
											  : wire.at(i);
		const QPointF b = corners.contains(i + 1) ? corners.value(i + 1).in
												  : wire.at(i + 1);
		const bool across = mode != Mode::None
				&& (horizontal ? isVertical(a, b) : isHorizontal(a, b));
		const bool slanted = mode != Mode::None && isSlanted(a, b);
		const bool hops_here = mode != Mode::None
				&& (horizontal ? isHorizontal(a, b) : isVertical(a, b));

		if (slanted || across)
		{
				//Along the segment, on the side a hop goes for the mode:
				//above for horizontal hops, on the right for vertical ones.
				//A segment across the mode, hopping over a track, takes the
				//side of the other mode.
			const QLineF line(a, b);
			const QPointF unit = (b - a) / line.length();
			const QPointF side = horizontal != across ? QPointF(0, -1)
													  : QPointF(1, 0);
			const qreal start = qRadiansToDegrees(qAtan2(unit.y(), -unit.x()));
				//Qt counts arc angles anticlockwise with y down
			const qreal middle = qDegreesToRadians(start + 90);
			const QPointF middle_direction(qCos(middle), -qSin(middle));
			const qreal sweep = middle_direction.x() * side.x()
					+ middle_direction.y() * side.y() > 0 ? 180 : -180;
			for (const QPointF &hop : hopsOnSegment(a, b, hops, horizontal))
			{
				const QRectF circle(hop.x() - radius, hop.y() - radius,
									2 * radius, 2 * radius);
				path.lineTo(hop - unit * radius);
				path.arcTo(circle, start, sweep);
			}
		}
		else if (hops_here)
		{
				//1 when the wire runs towards +x (or +y), -1 otherwise
			const qreal direction = horizontal ? (b.x() > a.x() ? 1 : -1)
											   : (b.y() > a.y() ? 1 : -1);
			for (const QPointF &hop : hopsOnSegment(a, b, hops, horizontal))
			{
				const QRectF circle(hop.x() - radius, hop.y() - radius,
									2 * radius, 2 * radius);
				if (horizontal) {
						//Over the top: from the left end to the right one, or back
					path.lineTo(hop.x() - direction * radius, hop.y());
					path.arcTo(circle, direction > 0 ? 180 : 0, direction > 0 ? -180 : 180);
				} else {
						//On the right: from the top end to the bottom one, or back
					path.lineTo(hop.x(), hop.y() - direction * radius);
					path.arcTo(circle, direction > 0 ? 90 : 270, direction > 0 ? -180 : 180);
				}
			}
		}
		path.lineTo(b);
		if (corners.contains(i + 1)) {
			WireCorners::addCorner(path, corners.value(i + 1));
		}
	}
	return path;
}

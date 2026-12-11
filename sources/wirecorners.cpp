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
#include "wirecorners.h"

#include <QLineF>
#include <QtMath>

namespace {
		//Points closer than this are the same point
	constexpr qreal tolerance = 0.01;
		//A bend smaller than this (radians) is drawn straight: no curve
		//would show, and the radius of its handle would be endless
	constexpr qreal smallest_bend = 0.02;

	qreal length(const QPointF &v) {
		return qSqrt(QPointF::dotProduct(v, v));
	}

	QPointF unit(const QPointF &v) {
		const qreal l = length(v);
		return l < tolerance ? QPointF() : v / l;
	}
}

/**
	@brief WireCorners::simplified
	@param wire : the points of a wire
	@return @p wire without points that are the same as the one before,
	nor points in the middle of a straight line: only the corners stay
	between the two ends
*/
QVector<QPointF> WireCorners::simplified(const QVector<QPointF> &wire)
{
	QVector<QPointF> points;
	for (const QPointF &point : wire)
	{
		if (!points.isEmpty() && length(point - points.last()) < tolerance)
			continue;
		if (points.size() >= 2)
		{
			const QPointF a = unit(points.last() - points.at(points.size() - 2));
			const QPointF b = unit(point - points.last());
				//Same direction: the last point is not a corner
			if (QPointF::dotProduct(a, b) > qCos(smallest_bend))
				points.removeLast();
		}
		points.append(point);
	}
	return points;
}

/**
	@brief WireCorners::corners
	@param wire : the points of a wire, as simplified() gives them
	@param radius : the radius asked for; with 0, the corners are still
	given, with no curve, so their handles can be shown
	@return the corners of @p wire that are drawn as a curve, in order.

	A curve may use the whole of a straight part that ends at a terminal,
	and half of one between two corners, so two curves never overlap.
	A wire that turns back on itself is left with that corner square.
*/
QList<WireCorners::Corner> WireCorners::corners(const QVector<QPointF> &wire,
												 qreal radius)
{
	QList<Corner> list;
	if (!(radius >= 0) || wire.size() < 3)
		return list;

	for (int i = 1 ; i < wire.size() - 1 ; ++i)
	{
		const QPointF p = wire.at(i);
		const qreal before = length(wire.at(i - 1) - p);
		const qreal after  = length(wire.at(i + 1) - p);
		if (before < tolerance || after < tolerance)
			continue;
		const QPointF u = (wire.at(i - 1) - p) / before;
		const QPointF v = (wire.at(i + 1) - p) / after;
		const qreal angle = qAcos(qBound(-1.0, QPointF::dotProduct(u, v), 1.0));
		if (angle < smallest_bend || angle > M_PI - smallest_bend)
			continue;

		const qreal half_tan = qTan(angle / 2);
		const qreal room_before = i == 1 ? before : before / 2;
		const qreal room_after = i == wire.size() - 2 ? after : after / 2;
		const qreal tangent = qMin(radius / half_tan,
								   qMin(room_before, room_after));

		Corner corner;
		corner.index = i;
		corner.point = p;
		corner.in = p + u * tangent;
		corner.out = p + v * tangent;
		corner.radius = tangent * half_tan;
		corner.angle = angle;
		corner.bisector = unit(u + v);
		list.append(corner);
	}
	return list;
}

/**
	@brief WireCorners::addCorner
	Add to @p path, which ends at @p corner 's start, the curve of
	@p corner : a circular arc, drawn as one cubic curve
*/
void WireCorners::addCorner(QPainterPath &path, const Corner &corner)
{
	const qreal turn = M_PI - corner.angle;
	const qreal control = 4.0 / 3.0 * qTan(turn / 4) * corner.radius;
	path.cubicTo(corner.in + unit(corner.point - corner.in) * control,
				 corner.out + unit(corner.point - corner.out) * control,
				 corner.out);
}

/**
	@brief WireCorners::path
	@param wire : the points of a wire
	@param radius : the radius of the corners, 0 for square corners
	@return the path of @p wire with a curve at each corner; with a
	radius of 0, the same path as the plain wire
*/
QPainterPath WireCorners::path(const QVector<QPointF> &wire, qreal radius)
{
	QPainterPath path;
	if (wire.isEmpty())
		return path;
	if (!(radius > 0))
	{
		path.moveTo(wire.first());
		for (int i = 1 ; i < wire.size() ; ++i)
			path.lineTo(wire.at(i));
		return path;
	}

	const QVector<QPointF> points = simplified(wire);
	const QList<Corner> list = corners(points, radius);
	path.moveTo(points.first());
	int next = 0;
	for (int i = 1 ; i < points.size() ; ++i)
	{
		if (next < list.size() && list.at(next).index == i)
		{
			path.lineTo(list.at(next).in);
			addCorner(path, list.at(next));
			++next;
		}
		else
			path.lineTo(points.at(i));
	}
	return path;
}

namespace {
	/**
		@return how far the handle of @p corner moves for one unit of
		radius. On the curve, that is how far the curve leaves the
		corner, which is next to nothing on a track bending a little:
		the handle is kept moving at least a quarter of the radius, so
		the curve of a gentle bend is as easy to size as a square one.
	*/
	qreal handleTravel(const WireCorners::Corner &corner)
	{
		return qMax(1 / qSin(corner.angle / 2) - 1, 0.25);
	}
}

/**
	@brief WireCorners::handle
	@param corner
	@param gap : distance from the curve to the handle, at least handle_gap
	@return where the handle resizing @p corner stands: on the bisector of
	the corner, @p gap inside the curve, or further on a gentle bend
	(@see handleTravel)
*/
QPointF WireCorners::handle(const Corner &corner, qreal gap)
{
	return corner.point + corner.bisector
			* (corner.radius * handleTravel(corner) + qMax(gap, handle_gap));
}

/**
	@brief WireCorners::radiusForHandle
	@param corner
	@param handle : where the handle is dragged
	@param gap : the gap handle() was given
	@return the radius that brings the handle of @p corner to @p handle,
	or as near as it can along the bisector of the corner: 0 when the
	handle is at the corner or outside it
*/
qreal WireCorners::radiusForHandle(const Corner &corner, const QPointF &handle,
								   qreal gap)
{
	const qreal along = QPointF::dotProduct(handle - corner.point,
											corner.bisector);
	return qMax(0.0, along - qMax(gap, handle_gap)) / handleTravel(corner);
}

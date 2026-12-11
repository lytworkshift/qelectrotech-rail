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
#ifndef WIRECORNERS_H
#define WIRECORNERS_H

#include <QList>
#include <QPainterPath>
#include <QPointF>
#include <QVector>

/**
	@brief The WireCorners namespace
	A curve drawn in place of each corner of a wire, so a wire can be drawn
	the way a track bends. The corner keeps its place: only the drawing
	changes. Every wire has the same radius at each of its corners; a
	corner too short for it gets the largest curve that fits.

	Works on any angle, so it serves the square corners of an orthogonal
	wire and the bends of a track wire alike. Kept free of any
	QGraphicsItem so the geometry can be tested on its own.
*/
namespace WireCorners
{
		/// One corner of a wire, as drawn with a radius
	struct Corner
	{
			/// Index of the corner in the simplified wire
		int index = -1;
			/// Where the two straight parts meet
		QPointF point;
			/// Where the curve starts and ends, on each straight part
		QPointF in, out;
			/// The radius drawn: the one asked for, or less if it does
			/// not fit
		qreal radius = 0;
			/// Angle between the two straight parts, in radians:
			/// pi / 2 for a square corner
		qreal angle = 0;
			/// Unit vector from the corner towards the inside of it,
			/// halfway between the two straight parts
		QPointF bisector;
	};

		/// Smallest distance from the curve to the handle that resizes it,
		/// in scene units, so the handle is not over the wire when the
		/// radius is 0
	constexpr qreal handle_gap = 6.0;

	QVector<QPointF> simplified(const QVector<QPointF> &wire);
	QList<Corner> corners(const QVector<QPointF> &wire, qreal radius);
	void addCorner(QPainterPath &path, const Corner &corner);
	QPainterPath path(const QVector<QPointF> &wire, qreal radius);
	QPointF handle(const Corner &corner, qreal gap = handle_gap);
	qreal radiusForHandle(const Corner &corner, const QPointF &handle,
						  qreal gap = handle_gap);
}

#endif // WIRECORNERS_H

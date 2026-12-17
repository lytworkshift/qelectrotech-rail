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
#include "trackbends.h"

#include <QLineF>
#include <QtMath>

/**
	@brief TrackBends::fromPoints
	@param points : the bends, in order from @p start to @p end
	@param start : the docking point of terminal 1
	@param end : the docking point of terminal 2
	@return the bends of a wire through @p points : those in the first
	half of the wire's length are held from terminal 1, the others from
	terminal 2
*/
TrackBends TrackBends::fromPoints(const QVector<QPointF> &points,
								  const QPointF &start,
								  const QPointF &end)
{
	QVector<QPointF> wire{start};
	wire << points << end;
	QVector<qreal> along{0};
	for (int i = 1 ; i < wire.size() ; ++i)
		along << along.last() + QLineF(wire.at(i - 1), wire.at(i)).length();

	TrackBends track;
	for (int i = 0 ; i < points.size() ; ++i)
	{
		Bend bend;
		bend.terminal = along.at(i + 1) <= along.last() / 2 ? 1 : 2;
		bend.offset = points.at(i) - (bend.terminal == 1 ? start : end);
		track.m_bends.append(bend);
	}
	return track;
}

/**
	@brief TrackBends::points
	@return the bends, from @p start (terminal 1) to @p end (terminal 2)
*/
QVector<QPointF> TrackBends::points(const QPointF &start,
									const QPointF &end) const
{
	QVector<QPointF> list;
	for (const Bend &bend : m_bends)
		list << (bend.terminal == 1 ? start : end) + bend.offset;
	return list;
}

/**
	@brief TrackBends::wire
	@return every point of the wire: @p start, the bends and @p end
*/
QVector<QPointF> TrackBends::wire(const QPointF &start,
								  const QPointF &end) const
{
	QVector<QPointF> list{start};
	list << points(start, end) << end;
	return list;
}

/**
	@brief TrackBends::withoutStraightBends
	@return these bends without those that make no bend: on the straight
	line between the points before and after them, within half a unit, or
	on one of them. This is how a bend is taken away: by moving it back in
	line.
*/
TrackBends TrackBends::withoutStraightBends(const QPointF &start,
											const QPointF &end) const
{
	return withoutStraightBends(start, end, start, end);
}

/**
	@brief TrackBends::withoutStraightBends
	@return as withoutStraightBends(start, end), for a wire that runs from
	@p start to @p first, where it is free to turn, and from @p last to
	@p end: the line a bend is in line with ends at @p first and @p last
*/
TrackBends TrackBends::withoutStraightBends(const QPointF &start,
											const QPointF &end,
											const QPointF &first,
											const QPointF &last) const
{
	TrackBends track = *this;
	for (int i = 0 ; i < track.m_bends.size() ; )
	{
		QVector<QPointF> wire = track.points(start, end);
		wire.prepend(first);
		wire.append(last);
		const QPointF before = wire.at(i);
		const QPointF bend = wire.at(i + 1);
		const QPointF after = wire.at(i + 2);
		const QLineF line(before, after);
		const qreal span = line.length();
		const qreal off_line = span > 0
				? qAbs((after.x() - before.x()) * (before.y() - bend.y())
					   - (before.x() - bend.x()) * (after.y() - before.y())) / span
				: QLineF(before, bend).length();
		const qreal along = span > 0
				? QPointF::dotProduct(bend - before, after - before) / (span * span)
				: 0;
		if (off_line < 0.5 && along >= 0 && along <= 1)
			track.m_bends.removeAt(i);
		else
			++i;
	}
	return track;
}

/**
	@brief TrackBends::turned
	@return these bends, with those held from @p terminal (1 or 2) turned
	by @p turn about it: the bends near a symbol go round with it when it
	is turned or mirrored, as its terminal does. @p turn has no
	translation.
*/
TrackBends TrackBends::turned(int terminal, const QTransform &turn) const
{
	TrackBends track = *this;
	for (Bend &bend : track.m_bends)
		if (bend.terminal == terminal)
			bend.offset = turn.map(bend.offset);
	return track;
}

/**
	@brief TrackBends::toXml
	Write the bends as "trackbend" children of @p conductor
*/
void TrackBends::toXml(QDomDocument &document, QDomElement &conductor) const
{
	for (const Bend &bend : m_bends)
	{
		QDomElement element = document.createElement(QStringLiteral("trackbend"));
		element.setAttribute(QStringLiteral("terminal"), bend.terminal);
		element.setAttribute(QStringLiteral("x"), QString::number(bend.offset.x()));
		element.setAttribute(QStringLiteral("y"), QString::number(bend.offset.y()));
		conductor.appendChild(element);
	}
}

/**
	@brief TrackBends::fromXml
	@return the bends written as "trackbend" children of @p conductor.
	A bend with a position that is not a finite number is left out.
*/
TrackBends TrackBends::fromXml(const QDomElement &conductor)
{
	TrackBends track;
	for (QDomElement element = conductor.firstChildElement(QStringLiteral("trackbend")) ;
		 !element.isNull() ;
		 element = element.nextSiblingElement(QStringLiteral("trackbend")))
	{
		bool x_ok = false, y_ok = false;
		const qreal x = element.attribute(QStringLiteral("x")).toDouble(&x_ok);
		const qreal y = element.attribute(QStringLiteral("y")).toDouble(&y_ok);
		if (!x_ok || !y_ok || !qIsFinite(x) || !qIsFinite(y))
			continue;
		Bend bend;
		bend.terminal = element.attribute(QStringLiteral("terminal")) == QLatin1String("2") ? 2 : 1;
		bend.offset = QPointF(x, y);
		track.m_bends.append(bend);
	}
	return track;
}

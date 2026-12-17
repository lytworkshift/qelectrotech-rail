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
#ifndef TRACKBENDS_H
#define TRACKBENDS_H

#include <QDomDocument>
#include <QDomElement>
#include <QList>
#include <QPointF>
#include <QTransform>
#include <QVector>

/**
	@brief The TrackBends class
	The bends of a track wire (ConductorProperties::Routing::Track): the
	points it runs through, in order, between its two terminals.

	Each bend is held from the terminal nearer to it along the wire, so a
	symbol moved alone takes the bends near it along, as a turnout takes
	the curves leaving it, and the bends near the other end stay where they
	are. Moving both symbols moves the whole wire, whatever order the two
	are moved in, and a copy pasted elsewhere keeps its shape.

	Kept free of any QGraphicsItem so it can be tested on its own.
*/
class TrackBends
{
	public:
			/// One bend, held from terminal 1 or terminal 2
		struct Bend
		{
			int terminal = 1;
			QPointF offset;
			bool operator==(const Bend &other) const {
				return terminal == other.terminal && offset == other.offset; }
		};

		TrackBends() = default;
		explicit TrackBends(const QList<Bend> &bends) : m_bends(bends) {}

		static TrackBends fromPoints(const QVector<QPointF> &points,
									 const QPointF &start,
									 const QPointF &end);
		QVector<QPointF> points(const QPointF &start,
								const QPointF &end) const;
		QVector<QPointF> wire(const QPointF &start,
							  const QPointF &end) const;
		TrackBends withoutStraightBends(const QPointF &start,
										const QPointF &end) const;
		TrackBends withoutStraightBends(const QPointF &start,
										const QPointF &end,
										const QPointF &first,
										const QPointF &last) const;
		TrackBends turned(int terminal, const QTransform &turn) const;

		bool isEmpty() const { return m_bends.isEmpty(); }
		int count() const { return m_bends.count(); }
		QList<Bend> bends() const { return m_bends; }

		void toXml(QDomDocument &document, QDomElement &conductor) const;
		static TrackBends fromXml(const QDomElement &conductor);

		bool operator==(const TrackBends &other) const {
			return m_bends == other.m_bends; }
		bool operator!=(const TrackBends &other) const {
			return !(*this == other); }

	private:
		QList<Bend> m_bends;
};

#endif // TRACKBENDS_H

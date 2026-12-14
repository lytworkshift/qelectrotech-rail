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
/*
	A terminal of a symbol pointing at an angle, in the symbol editor:
	turning it alone keeps its angle, and the angle and the orientation
	it gives are undone together, as soon as it is typed.
*/
#include "qetapptest.h"
#include "editor/editorcommands.h"
#include "editor/elementscene.h"
#include "editor/graphicspart/partterminal.h"
#include "editor/ui/qetelementeditor.h"
#include "editor/ui/terminaleditor.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QTemporaryDir>

class tst_terminalangleeditor : public QObject
{
	Q_OBJECT

	private:
		QTemporaryDir m_dir;
		QETElementEditor *m_editor = nullptr;

			/// A symbol of one terminal, pointing @p direction
		QString write(const QString &direction) const
		{
			const QString path = m_dir.filePath(QStringLiteral("t.elmt"));
			QFile file(path);
			if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
				return QString();
			file.write(QStringLiteral(R"(<definition type="element" link_type="simple" width="40" height="40" hotspot_x="20" hotspot_y="20">
<uuid uuid="{0c7b6f1e-2d4a-4e8b-9a31-5f6e7d8c9b10}"/>
<names><name lang="en">t</name></names>
<description>
<line x1="0" y1="0" x2="10" y2="0" style="line-style:normal;line-weight:thin;filling:none;color:black"/>
<terminal x="10" y="0" %1 uuid="{1d2e3f40-5a6b-4c7d-8e9f-a0b1c2d3e4f5}"/>
</description></definition>)").arg(direction).toUtf8());
			return path;
		}

		PartTerminal *terminal() const
		{
			for (QGraphicsItem *item : m_editor->elementScene()->items())
				if (auto *t = qgraphicsitem_cast<PartTerminal *>(item))
					return t;
			return nullptr;
		}

		void open(const QString &direction)
		{
			m_editor->elementScene()->reset();
			m_editor->fromFile(write(direction));
			QCoreApplication::processEvents();
		}

	private slots:
		void initTestCase()
		{
			QVERIFY(m_dir.isValid());
			m_editor = new QETElementEditor();
			QCoreApplication::processEvents();
		}

		void cleanupTestCase()
		{
			m_editor->elementScene()->reset();
			delete m_editor;
		}

			//The rotation of one terminal alone, undone
		void turningOneTerminalKeepsItsAngle()
		{
			open(QStringLiteral("orientation=\"n\" angle=\"30\""));
			PartTerminal *t = terminal();
			QVERIFY(t);
			QCOMPARE(t->angle(), 30.0);
			t->setSelected(true);

			ElementScene *scene = m_editor->elementScene();
			scene->undoStack().push(new RotateElementsCommand(scene));
			QCOMPARE(t->angle(), 120.0);
			QCOMPARE(int(t->orientation()), int(Qet::East));
			scene->undoStack().undo();
			QCOMPARE(t->angle(), 30.0);
			QCOMPARE(int(t->orientation()), int(Qet::North));
			scene->slot_deselectAll();
		}

			//An angle that a turn or a flip takes below 0 stays an angle,
			//and the undo gives it back
		void turnAndFlipThroughNorthKeepTheAngle()
		{
			open(QStringLiteral("orientation=\"w\" angle=\"300\""));
			PartTerminal *t = terminal();
			QVERIFY(t);
			QCOMPARE(t->angle(), 300.0);
			t->setSelected(true);

			ElementScene *scene = m_editor->elementScene();
			scene->undoStack().push(new RotateElementsCommand(scene));
			QCOMPARE(t->angle(), 30.0);
			scene->undoStack().undo();
			QCOMPARE(t->angle(), 300.0);
			QCOMPARE(int(t->orientation()), int(Qet::West));
			scene->slot_deselectAll();

			t->setAngle(200);
			t->flip(t->pos().y());
			QCOMPARE(t->angle(), 340.0);
			t->flip(t->pos().y());
			QCOMPARE(t->angle(), 200.0);
		}

			//A terminal without an angle turns as it always did
		void turningOneTerminalWithoutAngle()
		{
			open(QStringLiteral("orientation=\"e\""));
			PartTerminal *t = terminal();
			QVERIFY(t);
			t->setSelected(true);
			ElementScene *scene = m_editor->elementScene();
			scene->undoStack().push(new RotateElementsCommand(scene));
			QCOMPARE(t->angle(), -1.0);
			QCOMPARE(int(t->orientation()), int(Qet::South));
			scene->undoStack().undo();
			QCOMPARE(int(t->orientation()), int(Qet::East));
			scene->slot_deselectAll();
		}

			//An angle typed in, undone: the terminal points as before
		void undoAngleGivesBackTheOrientation()
		{
			open(QStringLiteral("orientation=\"w\""));
			PartTerminal *t = terminal();
			QVERIFY(t);
			TerminalEditor editor(m_editor);
			QVERIFY(editor.setPart(t));

			QDoubleSpinBox *angle = nullptr;
			for (QDoubleSpinBox *box : editor.findChildren<QDoubleSpinBox *>())
				if (box->minimum() == -1 && !box->specialValueText().isEmpty())
					angle = box;
			QVERIFY(angle);
			QCOMPARE(angle->value(), -1.0);

				//Leaving the box unedited changes nothing
			QUndoStack &stack = m_editor->elementScene()->undoStack();
			const int steps = stack.count();
			emit angle->editingFinished();
			QCOMPARE(stack.count(), steps);

			angle->setValue(10);
			emit angle->editingFinished();
			QCOMPARE(t->angle(), 10.0);
			QCOMPARE(int(t->orientation()), int(Qet::North));
			QCOMPARE(stack.count(), steps + 1);

			m_editor->elementScene()->undoStack().undo();
			QCOMPARE(t->angle(), -1.0);
			QCOMPARE(int(t->orientation()), int(Qet::West));
		}

			//An angle being typed is in the undo stack at once, without
			//leaving the box, and typing it digit by digit is one step
		void typedAngleIsOneStep()
		{
			open(QStringLiteral("orientation=\"w\""));
			PartTerminal *t = terminal();
			QVERIFY(t);
			TerminalEditor editor(m_editor);
			QVERIFY(editor.setPart(t));
			QDoubleSpinBox *angle = nullptr;
			for (QDoubleSpinBox *box : editor.findChildren<QDoubleSpinBox *>())
				if (box->minimum() == -1 && !box->specialValueText().isEmpty())
					angle = box;
			QVERIFY(angle);

			QUndoStack &stack = m_editor->elementScene()->undoStack();
			const int steps = stack.count();
			angle->setValue(3);
			angle->setValue(30);
			QCOMPARE(t->angle(), 30.0);
			QCOMPARE(stack.count(), steps + 1);

			stack.undo();
			QCOMPARE(t->angle(), -1.0);
			QCOMPARE(int(t->orientation()), int(Qet::West));
			stack.redo();
			QCOMPARE(t->angle(), 30.0);
			QCOMPARE(int(t->orientation()), int(Qet::North));

				//After another kind of change, a new step
			stack.push(new QUndoCommand(QStringLiteral("other")));
			angle->setValue(45);
			QCOMPARE(stack.count(), steps + 3);
			stack.undo();
			QCOMPARE(t->angle(), 30.0);
		}

			//An orientation picked over an angle, undone: the angle is back
		void undoOrientationGivesBackTheAngle()
		{
			open(QStringLiteral("orientation=\"n\" angle=\"30\""));
			PartTerminal *t = terminal();
			QVERIFY(t);
			TerminalEditor editor(m_editor);
			QVERIFY(editor.setPart(t));

			QComboBox *orientation = editor.findChild<QComboBox *>(
						QStringLiteral("m_orientation_cb"));
			QVERIFY(orientation);
			const int east = orientation->findData(Qet::East);
			QVERIFY(east >= 0);
			orientation->setCurrentIndex(east);
			emit orientation->activated(east);
			QCOMPARE(t->angle(), -1.0);
			QCOMPARE(int(t->orientation()), int(Qet::East));

			m_editor->elementScene()->undoStack().undo();
			QCOMPARE(t->angle(), 30.0);
			QCOMPARE(int(t->orientation()), int(Qet::North));
		}
};

QET_APP_TEST_MAIN(tst_terminalangleeditor)
#include "tst_terminalangleeditor.moc"

/******************************************************************************
 * QSkinny - Copyright (C) The authors
 *           SPDX-License-Identifier: BSD-3-Clause
 *****************************************************************************/

#include <SkinnyNamespace.h>

#include <QskControl.h>
#include <QskEvent.h>
#include <QskGesture.h>
#include <QskPanGestureRecognizer.h>
#include <QskWindow.h>

#include <QtTest>

namespace
{
    class Child : public QskControl
    {
      public:
        Child( QQuickItem* parent )
            : QskControl( parent )
        {
            setAcceptedMouseButtons( Qt::LeftButton );
        }

        void mousePressEvent( QMouseEvent* ) override
        {
            pressed++;
        }

        void mouseReleaseEvent( QMouseEvent* ) override
        {
            released++;
        }

        int pressed = 0;
        int released = 0;
    };

    // a gesture filtering parent, recognizing pans in one orientation
    class Panner : public QskControl
    {
      public:
        Panner( Qt::Orientation orientation, QQuickItem* parent = nullptr )
            : QskControl( parent )
        {
            setFiltersChildMouseEvents( true );
            setAcceptedMouseButtons( Qt::LeftButton );

            m_recognizer.setWatchedItem( this );
            m_recognizer.setOrientations( orientation );
            m_recognizer.setTimeout( 100 );
        }

        void gestureEvent( QskGestureEvent* event ) override
        {
            const auto gesture = event->gesture();

            if ( gesture->type() == QskGesture::Pan &&
                gesture->state() == QskGesture::Started )
            {
                pans++;
            }

            QskControl::gestureEvent( event );
        }

        int pans = 0;

      private:
        QskPanGestureRecognizer m_recognizer;
    };
}

class tst_QskGestureRecognizer : public QObject
{
    Q_OBJECT

  private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();

    void nestedHorizontalPan();

  private:
    void pan( const QPoint& from, const QPoint& to );

    QTest::QTouchEventSequence touch()
    {
        return QTest::touchEvent( m_window.get(), m_device );
    }

    decltype( QTest::createTouchDevice() ) m_device = nullptr;
    std::unique_ptr< QskWindow > m_window;

    Panner* m_outer = nullptr;
    Panner* m_inner = nullptr;
    Child* m_child = nullptr;
};

void tst_QskGestureRecognizer::initTestCase()
{
    Skinny::init();
    m_device = QTest::createTouchDevice();
}

/*
    A horizontal panner, containing a vertical panner, containing
    a child that is interested in the press.
 */
void tst_QskGestureRecognizer::init()
{
    m_window.reset( new QskWindow );
    m_window->resize( 300, 300 );

    m_outer = new Panner( Qt::Horizontal );
    m_outer->setGeometry( 0, 0, 300, 300 );

    m_inner = new Panner( Qt::Vertical, m_outer );
    m_inner->setGeometry( 0, 0, 300, 300 );

    m_child = new Child( m_inner );
    m_child->setGeometry( 50, 50, 200, 200 );

    m_window->addItem( m_outer );
    m_window->show();

    QVERIFY( QTest::qWaitForWindowExposed( m_window.get() ) );
}

void tst_QskGestureRecognizer::cleanup()
{
    m_window.reset();
}

void tst_QskGestureRecognizer::pan( const QPoint& from, const QPoint& to )
{
    touch().press( 0, from ).commit();

    const QPoint step = ( to - from ) / 20;

    for ( int i = 1; i < 20; i++ )
        touch().move( 0, from + i * step ).commit();

    touch().release( 0, to ).commit();
}

/*
    The inner recognizer sees the press first and rejects it later,
    as the movement is not vertical. The replayed events have to end up
    at the outer recognizer - not at the child.
 */
void tst_QskGestureRecognizer::nestedHorizontalPan()
{
    pan( QPoint( 230, 150 ), QPoint( 70, 150 ) );

    QTRY_COMPARE( m_outer->pans, 1 );

    QCOMPARE( m_inner->pans, 0 );
    QCOMPARE( m_child->pressed, 0 );
    QCOMPARE( m_child->released, 0 );
}

QTEST_MAIN( tst_QskGestureRecognizer )

#include "tst_qskgesturerecognizer.moc"

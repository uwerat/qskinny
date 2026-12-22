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
    // a child that accepts touch and counts the touch events it receives
    class TouchChild : public QskControl
    {
      public:
        TouchChild( QQuickItem* parent )
            : QskControl( parent )
        {
            setAcceptTouchEvents( true );
        }

        void touchEvent( QTouchEvent* event ) override
        {
            switch ( static_cast< int >( event->type() ) )
            {
                case QEvent::TouchBegin:
                    touchBegins++;
                    break;
                case QEvent::TouchUpdate:
                    touchUpdates++;
                    break;
                case QEvent::TouchEnd:
                    touchEnds++;
                    break;
            }

            event->accept();
        }

        int touchBegins = 0;
        int touchUpdates = 0;
        int touchEnds = 0;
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

    void childReceivesReplayedTouch();

  private:
    void pan( QskWindow*, const QPoint& from, const QPoint& to );

    decltype( QTest::createTouchDevice() ) m_device = nullptr;
};

void tst_QskGestureRecognizer::initTestCase()
{
    Skinny::init();
    m_device = QTest::createTouchDevice();
}

void tst_QskGestureRecognizer::pan(
    QskWindow* window, const QPoint& from, const QPoint& to )
{
    const auto touch = [ & ]() { return QTest::touchEvent( window, m_device ); };

    touch().press( 0, from ).commit();

    const QPoint step = ( to - from ) / 20;

    for ( int i = 1; i < 20; i++ )
        touch().move( 0, from + i * step ).commit();

    touch().release( 0, to ).commit();
}

/*
    The "map below a swipe view" case: a vertical panner rejects a horizontal
    drag; the touch events it buffered have to be replayed as real QTouchEvents
    to a touch-accepting child below it - not synthesized to mouse.
 */
void tst_QskGestureRecognizer::childReceivesReplayedTouch()
{
    QskWindow window;
    window.resize( 300, 300 );

    auto* panner = new Panner( Qt::Vertical );
    panner->setGeometry( 0, 0, 300, 300 );

    auto* child = new TouchChild( panner );
    child->setGeometry( 50, 50, 200, 200 );

    window.addItem( panner );
    window.show();

    QVERIFY( QTest::qWaitForWindowExposed( &window ) );

    // a horizontal drag - the vertical panner does not want it
    pan( &window, QPoint( 230, 150 ), QPoint( 70, 150 ) );

    // the panner rejected, so the child has to have seen the touch sequence
    QTRY_VERIFY( child->touchBegins >= 1 );
    QVERIFY( child->touchEnds >= 1 );
    QVERIFY( child->touchUpdates >= 1 );

    QCOMPARE( panner->pans, 0 );
}

QTEST_MAIN( tst_QskGestureRecognizer )

#include "tst_qskgesturerecognizer.moc"

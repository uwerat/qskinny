/******************************************************************************
 * QSkinny - Copyright (C) The authors
 *           SPDX-License-Identifier: BSD-3-Clause
 *****************************************************************************/

#include "QskGestureRecognizer.h"
#include "QskEvent.h"
#include "QskQuick.h"
#include "QskInternalMacros.h"

#include <qcoreapplication.h>
#include <qquickitem.h>
#include <qquickwindow.h>
#include <qvector.h>

#if QT_VERSION < QT_VERSION_CHECK( 6, 0, 0 )
    QSK_QT_PRIVATE_BEGIN
        #include <private/qquickwindow_p.h>
    QSK_QT_PRIVATE_END
#endif

static QInputEvent* qskClonedInputEvent( const QInputEvent* event )
{
#if QT_VERSION < QT_VERSION_CHECK( 6, 0, 0 )
    const auto type = event->type();

    if ( type != QEvent::MouseButtonPress && type != QEvent::MouseMove
        && type != QEvent::MouseButtonRelease )
    {
        return nullptr; // never reached: only mouse events are buffered on Qt5
    }

    auto clonedEvent = QQuickWindowPrivate::cloneMouseEvent(
        static_cast< QMouseEvent* >( const_cast< QInputEvent* >( event ) ), nullptr );
#else
    auto clonedEvent = event->clone();
#endif

    clonedEvent->setAccepted( false );

    return clonedEvent;
}

class QskGestureRecognizer::PrivateData
{
  public:
    void startTimer( QskGestureRecognizer* recognizer )
    {
        if ( timeoutId >= 0 )
        {
            // warning
        }

        if ( timeout <= 0 )
        {
            // warning
        }

        timeoutId = recognizer->startTimer( timeout );
    }

    void stopTimer( QskGestureRecognizer* recognizer )
    {
        if ( timeoutId >= 0 )
        {
            recognizer->killTimer( timeoutId );
            timeoutId = -1;
        }
    }

    inline Qt::MouseButtons effectiveMouseButtons() const
    {
        if ( buttons != Qt::NoButton )
            return buttons;

        return watchedItem->acceptedMouseButtons();
    }

    QPointer< QQuickItem > watchedItem = nullptr;
    QPointer< QQuickItem > targetItem = nullptr;

    QVector< QInputEvent* > pendingEvents;

    quint64 timestampStarted = 0;
    quint64 timestampProcessed = 0;

    int timeoutId = -1;
    int timeout = -1; // ms

    Qt::MouseButtons buttons = Qt::NoButton;

    unsigned char state = QskGestureRecognizer::Idle;
    bool rejectOnTimeout = true;
    bool expired = false;

#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
    bool watchedItemAcceptedTouch = false;
#endif
};

QskGestureRecognizer::QskGestureRecognizer( QObject* parent )
    : QObject( parent )
    , m_data( new PrivateData() )
{
}

QskGestureRecognizer::~QskGestureRecognizer()
{
    qDeleteAll( m_data->pendingEvents );
}

void QskGestureRecognizer::setWatchedItem( QQuickItem* item )
{
    if ( m_data->watchedItem )
    {
        m_data->watchedItem->removeEventFilter( this );

#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        m_data->watchedItem->setAcceptTouchEvents( m_data->watchedItemAcceptedTouch );
#endif

        reset();
    }

    m_data->watchedItem = item;

    if ( m_data->watchedItem )
    {
        m_data->watchedItem->installEventFilter( this );

#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        /*
            In Qt6 an item only receives QTouchEvents when it explicitly accepts
            them - otherwise touch is synthesized to mouse ( see
            QQuickDeliveryAgentPrivate::deliverMatchingPointsToItem ). As the
            recognizer needs the raw touch stream while holding a touch grab - and
            we can't know whether an item further down the delivery is interested
            in touch - we always opt in here, restoring the previous setting once
            the item is no longer watched.
         */
        m_data->watchedItemAcceptedTouch = m_data->watchedItem->acceptTouchEvents();
        m_data->watchedItem->setAcceptTouchEvents( true );
#endif
    }

    /*
        // doing those here: ???
        m_data->watchedItem->setFiltersChildMouseEvents();
        m_data->watchedItem->setAcceptedMouseButtons();
     */
}

QQuickItem* QskGestureRecognizer::watchedItem() const
{
    return m_data->watchedItem;
}

void QskGestureRecognizer::setTargetItem( QQuickItem* item )
{
    m_data->targetItem = item;
}

QQuickItem* QskGestureRecognizer::targetItem() const
{
    return m_data->targetItem;
}

void QskGestureRecognizer::setAcceptedMouseButtons( Qt::MouseButtons buttons )
{
    m_data->buttons = buttons;
}

Qt::MouseButtons QskGestureRecognizer::acceptedMouseButtons() const
{
    return m_data->buttons;
}

bool QskGestureRecognizer::isAcceptedPos( const QPointF& pos ) const
{
    return m_data->watchedItem && m_data->watchedItem->contains( pos );
}

void QskGestureRecognizer::setRejectOnTimeout( bool on )
{
    m_data->rejectOnTimeout = on;
}

bool QskGestureRecognizer::rejectOnTimeout() const
{
    return m_data->rejectOnTimeout;
}

void QskGestureRecognizer::setTimeout( int ms )
{
    m_data->timeout = ms;
}

int QskGestureRecognizer::timeout() const
{
    return m_data->timeout;
}

void QskGestureRecognizer::timerEvent( QTimerEvent* event )
{
    if ( event->timerId() == m_data->timeoutId )
    {
        m_data->stopTimer( this );

        if ( m_data->rejectOnTimeout )
        {
            reject();
            m_data->expired = true;
        }

        return;
    }

    Inherited::timerEvent( event );
}

quint64 QskGestureRecognizer::timestampStarted() const
{
    return m_data->timestampStarted;
}

void QskGestureRecognizer::setState( State state )
{
    if ( state != m_data->state )
    {
        const auto oldState = static_cast< State >( m_data->state );
        m_data->state = state;

        Q_EMIT stateChanged( oldState, state );
    }
}

QskGestureRecognizer::State QskGestureRecognizer::state() const
{
    return static_cast< QskGestureRecognizer::State >( m_data->state );
}

bool QskGestureRecognizer::eventFilter( QObject* object, QEvent* event)
{
    auto& watchedItem = m_data->watchedItem;

    if ( ( object == watchedItem ) &&
        ( static_cast< int >( event->type() ) == QskEvent::GestureFilter ) )
    {
        if ( !watchedItem->isEnabled() || !watchedItem->isVisible()
            || watchedItem->window() == nullptr )
        {
            reset();
            return false;
        }

        auto ev = static_cast< QskGestureFilterEvent* >( event );
        ev->setMaybeGesture( maybeGesture( ev->item(), ev->event() ) );

        return ev->maybeGesture();
    }

    return false;
}

bool QskGestureRecognizer::maybeGesture(
    const QQuickItem* item, const QEvent* event )
{
    switch( static_cast< int >( event->type() ) )
    {
        case QEvent::UngrabMouse:
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        case QEvent::TouchCancel:
#endif
        {
            if ( m_data->state != Idle )
            {
                /*
                    Our mouse grab was taken away ( UngrabMouse ) or the touch
                    sequence got cancelled ( TouchCancel ) - either way we have
                    to give up.
                 */
                reset();
                return true;
            }

            return false;
        }
        case QEvent::MouseButtonPress:
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        case QEvent::TouchBegin:
#endif
        {
            if ( state() != Idle )
            {
                qWarning() << "QskGestureRecognizer: pressed, while not being idle";
                return false;
            }

            const auto inputEvent = static_cast< const QInputEvent* >( event );

            if ( inputEvent->timestamp() > m_data->timestampProcessed )
            {
                m_data->timestampProcessed = inputEvent->timestamp();
            }
            else
            {
                /*
                    An event might appear several times:

                        - we ran into a timeout and reposted the events

                        - we rejected because the event sequence does
                          not match the acceptance criterions and reposted
                          the events

                        - another gesture recognizer for a child item
                          has reposted the events because of the reasons above

                    For most situations we can simply skip processing already
                    processed events with the exception of a timeout. Here we might
                    have to retry without timeout, when none of the items was
                    accepting the events. This specific situation is indicated by
                    item set to null.
                 */

                if ( item || !m_data->expired )
                    return false;
            }

            return processInputEvent( item, inputEvent );
        }
        case QEvent::MouseMove:
        case QEvent::MouseButtonRelease:
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
#endif
        {
            if ( state() <= Idle )
                return false;

            const auto inputEvent = static_cast< const QInputEvent* >( event );
            return processInputEvent( item, inputEvent );
        }
    }

    return false;
}

bool QskGestureRecognizer::processInputEvent(
    const QQuickItem* item, const QInputEvent* event )
{
    auto& watchedItem = m_data->watchedItem;

    const auto type = static_cast< int >( event->type() );

    const auto pos = watchedItem->mapFromScene( qskInputPosition( event ) );
    const auto timestamp = event->timestamp();

    if ( type == QEvent::MouseButtonPress
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        || type == QEvent::TouchBegin
#endif
        )
    {
        if ( !isAcceptedPos( pos ) )
            return false;

        if ( m_data->state != Idle )
        {
            // should not happen, when using the recognizer correctly
            qWarning() << "QskGestureRecognizer: pressed, while not being idle";
            abort();
            return false;
        }

        /*
            We try to grab the input for watchedItem and indicate, that we want
            to keep it. Then all following events of the sequence should end up
            at watchedItem.
         */
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        if ( type == QEvent::TouchBegin )
        {
            /*
                As watchedItem accepts touch events ( see setWatchedItem ) there
                is no synthesized mouse shadow competing for the same QEventPoint.
             */
            if ( !qskGrabTouch( watchedItem, static_cast< const QTouchEvent* >( event ) ) )
                return false;
        }
        else
#endif
        {
            const auto mouseEvent = static_cast< const QMouseEvent* >( event );

            if ( !( m_data->effectiveMouseButtons() & mouseEvent->button() ) )
                return false;

            if ( !qskGrabMouse( watchedItem ) )
                return false;
        }

        m_data->timestampStarted = timestamp;

        if ( m_data->timeout != 0 )
        {
            /*
                We need to be able to replay the sequence in case we later find
                out, that we don't want to handle it.
             */

            m_data->stopTimer( this );

            if ( m_data->timeout > 0 )
                m_data->startTimer( this );

            setState( Pending );
        }
        else
        {
            accept();
        }
    }

    if ( m_data->state <= Idle )
        return false;

    if ( m_data->state == Pending )
        m_data->pendingEvents += qskClonedInputEvent( event );

    switch ( type )
    {
        case QEvent::MouseButtonPress:
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        case QEvent::TouchBegin:
#endif
            processPress( pos, timestamp, item == nullptr );
            break;

        case QEvent::MouseMove:
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        case QEvent::TouchUpdate:
#endif
            processMove( pos, timestamp );
            break;

        case QEvent::MouseButtonRelease:
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        case QEvent::TouchEnd:
#endif
        {
            if ( m_data->state == Pending )
            {
                reject();
            }
            else
            {
                processRelease( pos, timestamp );
                reset();
            }
            break;
        }
    }

    return true;
}

void QskGestureRecognizer::processPress(
    const QPointF& pos, quint64 timestamp, bool isFinal )
{
    Q_UNUSED( pos );
    Q_UNUSED( timestamp );
    Q_UNUSED( isFinal );
}

void QskGestureRecognizer::processMove( const QPointF& pos, quint64 timestamp )
{
    Q_UNUSED( pos );
    Q_UNUSED( timestamp );
}

void QskGestureRecognizer::processRelease( const QPointF& pos, quint64 timestamp )
{
    Q_UNUSED( pos );
    Q_UNUSED( timestamp );
}

void QskGestureRecognizer::accept()
{
    m_data->stopTimer( this );

    qDeleteAll( m_data->pendingEvents );
    m_data->pendingEvents.clear();

    setState( Accepted );
}

void QskGestureRecognizer::reject()
{
    /*
        Moving the events to a local buffer, so that we can clear
        m_data->pendingEvents before replaying them.
     */
    const auto events = m_data->pendingEvents;
    m_data->pendingEvents.clear();

    reset();

    /*
        Replaying synchronously ( sendEvent ), not posted: Qt removes a
        released touch point from QPointingDevicePrivate::activePoints as
        soon as QGuiApplicationPrivate::processTouchEvent has delivered the
        event. A posted replay would run in a later event-loop pass, when
        the point is already gone, and re-grabbing it would fail with
        "point is not in activePoints". Sending replays the events while
        the live sequence is still being processed and the points are
        still active.
     */

    if ( !events.isEmpty() )
    {
        if ( auto watchedItem = m_data->watchedItem )
        {
            if ( const auto window = watchedItem->window() )
            {
                for ( auto event : events )
                    QCoreApplication::sendEvent( window, event );
            }
        }

        qDeleteAll( events );
    }
}

void QskGestureRecognizer::abort()
{
    reset();
}

void QskGestureRecognizer::reset()
{
    m_data->stopTimer( this );
    qskUngrabMouse( m_data->watchedItem );

#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
    qskUngrabTouch( m_data->watchedItem );
#endif

    qDeleteAll( m_data->pendingEvents );
    m_data->pendingEvents.clear();

    m_data->timestampStarted = 0;
    m_data->expired = false;

    setState( Idle );
}

#include "moc_QskGestureRecognizer.cpp"

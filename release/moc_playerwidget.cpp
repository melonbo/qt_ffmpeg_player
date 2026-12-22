/****************************************************************************
** Meta object code from reading C++ file 'playerwidget.h'
**
** Created by: The Qt Meta Object Compiler version 67 (Qt 5.12.0)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../playerwidget.h"
#include <QtCore/qbytearray.h>
#include <QtCore/qmetatype.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'playerwidget.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 67
#error "This file was generated using the moc from 5.12.0. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

QT_BEGIN_MOC_NAMESPACE
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
struct qt_meta_stringdata_PlayerWidget_t {
    QByteArrayData data[23];
    char stringdata0[301];
};
#define QT_MOC_LITERAL(idx, ofs, len) \
    Q_STATIC_BYTE_ARRAY_DATA_HEADER_INITIALIZER_WITH_OFFSET(len, \
    qptrdiff(offsetof(qt_meta_stringdata_PlayerWidget_t, stringdata0) + ofs \
        - idx * sizeof(QByteArrayData)) \
    )
static const qt_meta_stringdata_PlayerWidget_t qt_meta_stringdata_PlayerWidget = {
    {
QT_MOC_LITERAL(0, 0, 12), // "PlayerWidget"
QT_MOC_LITERAL(1, 13, 15), // "playerActivated"
QT_MOC_LITERAL(2, 29, 0), // ""
QT_MOC_LITERAL(3, 30, 13), // "PlayerWidget*"
QT_MOC_LITERAL(4, 44, 6), // "player"
QT_MOC_LITERAL(5, 51, 10), // "fileOpened"
QT_MOC_LITERAL(6, 62, 8), // "filePath"
QT_MOC_LITERAL(7, 71, 12), // "stateChanged"
QT_MOC_LITERAL(8, 84, 15), // "playlistChanged"
QT_MOC_LITERAL(9, 100, 21), // "onProgressSliderMoved"
QT_MOC_LITERAL(10, 122, 8), // "position"
QT_MOC_LITERAL(11, 131, 24), // "onProgressSliderReleased"
QT_MOC_LITERAL(12, 156, 13), // "onMuteToggled"
QT_MOC_LITERAL(13, 170, 7), // "checked"
QT_MOC_LITERAL(14, 178, 11), // "updateFrame"
QT_MOC_LITERAL(15, 190, 9), // "pumpAudio"
QT_MOC_LITERAL(16, 200, 17), // "onVideoFrameReady"
QT_MOC_LITERAL(17, 218, 17), // "onAudioFrameReady"
QT_MOC_LITERAL(18, 236, 18), // "onDecodingFinished"
QT_MOC_LITERAL(19, 255, 7), // "session"
QT_MOC_LITERAL(20, 263, 15), // "onDecodingError"
QT_MOC_LITERAL(21, 279, 5), // "error"
QT_MOC_LITERAL(22, 285, 15) // "onSeekCompleted"

    },
    "PlayerWidget\0playerActivated\0\0"
    "PlayerWidget*\0player\0fileOpened\0"
    "filePath\0stateChanged\0playlistChanged\0"
    "onProgressSliderMoved\0position\0"
    "onProgressSliderReleased\0onMuteToggled\0"
    "checked\0updateFrame\0pumpAudio\0"
    "onVideoFrameReady\0onAudioFrameReady\0"
    "onDecodingFinished\0session\0onDecodingError\0"
    "error\0onSeekCompleted"
};
#undef QT_MOC_LITERAL

static const uint qt_meta_data_PlayerWidget[] = {

 // content:
       8,       // revision
       0,       // classname
       0,    0, // classinfo
      14,   14, // methods
       0,    0, // properties
       0,    0, // enums/sets
       0,    0, // constructors
       0,       // flags
       4,       // signalCount

 // signals: name, argc, parameters, tag, flags
       1,    1,   84,    2, 0x06 /* Public */,
       5,    2,   87,    2, 0x06 /* Public */,
       7,    1,   92,    2, 0x06 /* Public */,
       8,    0,   95,    2, 0x06 /* Public */,

 // slots: name, argc, parameters, tag, flags
       9,    1,   96,    2, 0x08 /* Private */,
      11,    0,   99,    2, 0x08 /* Private */,
      12,    1,  100,    2, 0x08 /* Private */,
      14,    0,  103,    2, 0x08 /* Private */,
      15,    0,  104,    2, 0x08 /* Private */,
      16,    0,  105,    2, 0x08 /* Private */,
      17,    0,  106,    2, 0x08 /* Private */,
      18,    1,  107,    2, 0x08 /* Private */,
      20,    2,  110,    2, 0x08 /* Private */,
      22,    1,  115,    2, 0x08 /* Private */,

 // signals: parameters
    QMetaType::Void, 0x80000000 | 3,    4,
    QMetaType::Void, 0x80000000 | 3, QMetaType::QString,    4,    6,
    QMetaType::Void, 0x80000000 | 3,    4,
    QMetaType::Void,

 // slots: parameters
    QMetaType::Void, QMetaType::Int,   10,
    QMetaType::Void,
    QMetaType::Void, QMetaType::Bool,   13,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void, QMetaType::ULongLong,   19,
    QMetaType::Void, QMetaType::QString, QMetaType::ULongLong,   21,   19,
    QMetaType::Void, QMetaType::Double,   10,

       0        // eod
};

void PlayerWidget::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    if (_c == QMetaObject::InvokeMetaMethod) {
        PlayerWidget *_t = static_cast<PlayerWidget *>(_o);
        Q_UNUSED(_t)
        switch (_id) {
        case 0: _t->playerActivated((*reinterpret_cast< PlayerWidget*(*)>(_a[1]))); break;
        case 1: _t->fileOpened((*reinterpret_cast< PlayerWidget*(*)>(_a[1])),(*reinterpret_cast< const QString(*)>(_a[2]))); break;
        case 2: _t->stateChanged((*reinterpret_cast< PlayerWidget*(*)>(_a[1]))); break;
        case 3: _t->playlistChanged(); break;
        case 4: _t->onProgressSliderMoved((*reinterpret_cast< int(*)>(_a[1]))); break;
        case 5: _t->onProgressSliderReleased(); break;
        case 6: _t->onMuteToggled((*reinterpret_cast< bool(*)>(_a[1]))); break;
        case 7: _t->updateFrame(); break;
        case 8: _t->pumpAudio(); break;
        case 9: _t->onVideoFrameReady(); break;
        case 10: _t->onAudioFrameReady(); break;
        case 11: _t->onDecodingFinished((*reinterpret_cast< quint64(*)>(_a[1]))); break;
        case 12: _t->onDecodingError((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< quint64(*)>(_a[2]))); break;
        case 13: _t->onSeekCompleted((*reinterpret_cast< double(*)>(_a[1]))); break;
        default: ;
        }
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        switch (_id) {
        default: *reinterpret_cast<int*>(_a[0]) = -1; break;
        case 0:
            switch (*reinterpret_cast<int*>(_a[1])) {
            default: *reinterpret_cast<int*>(_a[0]) = -1; break;
            case 0:
                *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType< PlayerWidget* >(); break;
            }
            break;
        case 1:
            switch (*reinterpret_cast<int*>(_a[1])) {
            default: *reinterpret_cast<int*>(_a[0]) = -1; break;
            case 0:
                *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType< PlayerWidget* >(); break;
            }
            break;
        case 2:
            switch (*reinterpret_cast<int*>(_a[1])) {
            default: *reinterpret_cast<int*>(_a[0]) = -1; break;
            case 0:
                *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType< PlayerWidget* >(); break;
            }
            break;
        }
    } else if (_c == QMetaObject::IndexOfMethod) {
        int *result = reinterpret_cast<int *>(_a[0]);
        {
            using _t = void (PlayerWidget::*)(PlayerWidget * );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&PlayerWidget::playerActivated)) {
                *result = 0;
                return;
            }
        }
        {
            using _t = void (PlayerWidget::*)(PlayerWidget * , const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&PlayerWidget::fileOpened)) {
                *result = 1;
                return;
            }
        }
        {
            using _t = void (PlayerWidget::*)(PlayerWidget * );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&PlayerWidget::stateChanged)) {
                *result = 2;
                return;
            }
        }
        {
            using _t = void (PlayerWidget::*)();
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&PlayerWidget::playlistChanged)) {
                *result = 3;
                return;
            }
        }
    }
}

QT_INIT_METAOBJECT const QMetaObject PlayerWidget::staticMetaObject = { {
    &QWidget::staticMetaObject,
    qt_meta_stringdata_PlayerWidget.data,
    qt_meta_data_PlayerWidget,
    qt_static_metacall,
    nullptr,
    nullptr
} };


const QMetaObject *PlayerWidget::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *PlayerWidget::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_PlayerWidget.stringdata0))
        return static_cast<void*>(this);
    return QWidget::qt_metacast(_clname);
}

int PlayerWidget::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QWidget::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 14)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 14;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 14)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 14;
    }
    return _id;
}

// SIGNAL 0
void PlayerWidget::playerActivated(PlayerWidget * _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 0, _a);
}

// SIGNAL 1
void PlayerWidget::fileOpened(PlayerWidget * _t1, const QString & _t2)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)) };
    QMetaObject::activate(this, &staticMetaObject, 1, _a);
}

// SIGNAL 2
void PlayerWidget::stateChanged(PlayerWidget * _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 2, _a);
}

// SIGNAL 3
void PlayerWidget::playlistChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}
QT_WARNING_POP
QT_END_MOC_NAMESPACE

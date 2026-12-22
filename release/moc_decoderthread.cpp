/****************************************************************************
** Meta object code from reading C++ file 'decoderthread.h'
**
** Created by: The Qt Meta Object Compiler version 67 (Qt 5.12.0)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../decoderthread.h"
#include <QtCore/qbytearray.h>
#include <QtCore/qmetatype.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'decoderthread.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 67
#error "This file was generated using the moc from 5.12.0. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

QT_BEGIN_MOC_NAMESPACE
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
struct qt_meta_stringdata_DecoderThread_t {
    QByteArrayData data[10];
    char stringdata0[115];
};
#define QT_MOC_LITERAL(idx, ofs, len) \
    Q_STATIC_BYTE_ARRAY_DATA_HEADER_INITIALIZER_WITH_OFFSET(len, \
    qptrdiff(offsetof(qt_meta_stringdata_DecoderThread_t, stringdata0) + ofs \
        - idx * sizeof(QByteArrayData)) \
    )
static const qt_meta_stringdata_DecoderThread_t qt_meta_stringdata_DecoderThread = {
    {
QT_MOC_LITERAL(0, 0, 13), // "DecoderThread"
QT_MOC_LITERAL(1, 14, 16), // "decodingFinished"
QT_MOC_LITERAL(2, 31, 0), // ""
QT_MOC_LITERAL(3, 32, 7), // "session"
QT_MOC_LITERAL(4, 40, 13), // "decodingError"
QT_MOC_LITERAL(5, 54, 5), // "error"
QT_MOC_LITERAL(6, 60, 15), // "videoFrameReady"
QT_MOC_LITERAL(7, 76, 15), // "audioFrameReady"
QT_MOC_LITERAL(8, 92, 13), // "seekCompleted"
QT_MOC_LITERAL(9, 106, 8) // "position"

    },
    "DecoderThread\0decodingFinished\0\0session\0"
    "decodingError\0error\0videoFrameReady\0"
    "audioFrameReady\0seekCompleted\0position"
};
#undef QT_MOC_LITERAL

static const uint qt_meta_data_DecoderThread[] = {

 // content:
       8,       // revision
       0,       // classname
       0,    0, // classinfo
       5,   14, // methods
       0,    0, // properties
       0,    0, // enums/sets
       0,    0, // constructors
       0,       // flags
       5,       // signalCount

 // signals: name, argc, parameters, tag, flags
       1,    1,   39,    2, 0x06 /* Public */,
       4,    2,   42,    2, 0x06 /* Public */,
       6,    0,   47,    2, 0x06 /* Public */,
       7,    0,   48,    2, 0x06 /* Public */,
       8,    1,   49,    2, 0x06 /* Public */,

 // signals: parameters
    QMetaType::Void, QMetaType::ULongLong,    3,
    QMetaType::Void, QMetaType::QString, QMetaType::ULongLong,    5,    3,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void, QMetaType::Double,    9,

       0        // eod
};

void DecoderThread::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    if (_c == QMetaObject::InvokeMetaMethod) {
        DecoderThread *_t = static_cast<DecoderThread *>(_o);
        Q_UNUSED(_t)
        switch (_id) {
        case 0: _t->decodingFinished((*reinterpret_cast< quint64(*)>(_a[1]))); break;
        case 1: _t->decodingError((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< quint64(*)>(_a[2]))); break;
        case 2: _t->videoFrameReady(); break;
        case 3: _t->audioFrameReady(); break;
        case 4: _t->seekCompleted((*reinterpret_cast< double(*)>(_a[1]))); break;
        default: ;
        }
    } else if (_c == QMetaObject::IndexOfMethod) {
        int *result = reinterpret_cast<int *>(_a[0]);
        {
            using _t = void (DecoderThread::*)(quint64 );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&DecoderThread::decodingFinished)) {
                *result = 0;
                return;
            }
        }
        {
            using _t = void (DecoderThread::*)(const QString & , quint64 );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&DecoderThread::decodingError)) {
                *result = 1;
                return;
            }
        }
        {
            using _t = void (DecoderThread::*)();
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&DecoderThread::videoFrameReady)) {
                *result = 2;
                return;
            }
        }
        {
            using _t = void (DecoderThread::*)();
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&DecoderThread::audioFrameReady)) {
                *result = 3;
                return;
            }
        }
        {
            using _t = void (DecoderThread::*)(double );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&DecoderThread::seekCompleted)) {
                *result = 4;
                return;
            }
        }
    }
}

QT_INIT_METAOBJECT const QMetaObject DecoderThread::staticMetaObject = { {
    &QThread::staticMetaObject,
    qt_meta_stringdata_DecoderThread.data,
    qt_meta_data_DecoderThread,
    qt_static_metacall,
    nullptr,
    nullptr
} };


const QMetaObject *DecoderThread::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *DecoderThread::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_DecoderThread.stringdata0))
        return static_cast<void*>(this);
    return QThread::qt_metacast(_clname);
}

int DecoderThread::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QThread::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 5)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 5;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 5)
            *reinterpret_cast<int*>(_a[0]) = -1;
        _id -= 5;
    }
    return _id;
}

// SIGNAL 0
void DecoderThread::decodingFinished(quint64 _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 0, _a);
}

// SIGNAL 1
void DecoderThread::decodingError(const QString & _t1, quint64 _t2)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)) };
    QMetaObject::activate(this, &staticMetaObject, 1, _a);
}

// SIGNAL 2
void DecoderThread::videoFrameReady()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void DecoderThread::audioFrameReady()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void DecoderThread::seekCompleted(double _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 4, _a);
}
QT_WARNING_POP
QT_END_MOC_NAMESPACE

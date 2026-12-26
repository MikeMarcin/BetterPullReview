// The common Qt types, described in full for LLDB. A macOS Debug graph
// compiles everything else with -fno-standalone-debug, which expects a type's
// description to be in the library that defines it, and Qt ships none. Built
// only there and linked into every image that uses this adapter
// (bpr_attach_debug_types in cmake/BprDebugInfo.cmake). Nothing calls it.
#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QByteArray>
#include <QColor>
#include <QDialog>
#include <QEvent>
#include <QFont>
#include <QLayout>
#include <QMainWindow>
#include <QMenu>
#include <QObject>
#include <QPalette>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QWidget>

struct bpr_qt_debug_types
{
	QAbstractItemModel*  ItemModel{ };
	QAbstractItemView*   ItemView{ };
	QAbstractScrollArea* ScrollArea{ };
	QApplication*        Application{ };
	QDialog*             Dialog{ };
	QEvent*              Event{ };
	QLayout*             Layout{ };
	QMainWindow*         MainWindow{ };
	QMenu*               Menu{ };
	QObject*             Object{ };
	QWidget*             Widget{ };
	QByteArray           Bytes;
	QColor               Color;
	QFont                Font;
	QModelIndex          Index;
	QPalette             Palette;
	QPointer<QWidget>    Pointer;
	QString              Text;
	QStringList          Texts;
	QVariant             Variant;
};

extern "C" auto bpr_qt_debug_types_anchor(const bpr_qt_debug_types* aTypes) -> const void*
{
	return aTypes;
}

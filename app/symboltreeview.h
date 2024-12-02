#ifndef SYMBOLTREEVIEW_H
#define SYMBOLTREEVIEW_H

#ifndef NDEBUG

#include <QTreeWidget>

#include <forscape_parse_tree.h>
#include <forscape_symbol_table.h>

class SymbolTreeView : public QTreeWidget {
public:
    SymbolTreeView(const Forscape::Code::SymbolTable& symbol_table);
};

#endif

#endif // SYMBOLTREEVIEW_H

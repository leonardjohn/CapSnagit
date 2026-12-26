#pragma once
class QWidget;
namespace capsnag {
class ImageDocument;
// Returns true if any edit was committed (all edits are individually undoable).
bool manageAnnotations(QWidget* parent,ImageDocument& document);
}

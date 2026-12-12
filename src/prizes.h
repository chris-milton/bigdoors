#pragma once

#include <QString>
#include <QStringList>

class QPainter;

// What can stand behind the doors for the reveal, one at a time: a mystery
// prize under a cloth, the show's host, or a prize with a model presenting
// it. The host and the models are the app's own generic figures, not anyone
// real.
namespace Prizes {

// Each one's key, in the order the menu lists them; the first is where the
// app starts.
QStringList keys();

// Whether the spotlight falls on it: not on the painted beach, lit by its
// own sunset.
bool spotlit(const QString &key);

// Draws it on the stage behind the doors, in meters: centered on the center
// line, the floor at y = 0 and y upward, in an opening this wide each side
// of the center and this tall. An unknown key draws nothing.
void paint(QPainter *p, const QString &key, double halfWidth, double height);

} // namespace Prizes

#pragma once

#include <QString>
#include <QVariantList>

// Audio input devices, read from PipeWire (pw-dump). KPipeWire records "the
// default input"; to use another device Kapture moves its own microphone stream
// there afterwards, the way volume controls do: by setting the stream's
// target.object in the default metadata, which WirePlumber follows.
namespace AudioDevices
{
// [{ value: node.name, text: description }], sorted by description.
QVariantList inputs();
// Moves this process's microphone stream to the input named nodeName.
// Returns false while the stream does not exist yet.
bool moveOwnMicrophone(const QString &nodeName);
}

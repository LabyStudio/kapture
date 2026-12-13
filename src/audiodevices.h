#pragma once

#include <QString>
#include <QVariantList>

#include <functional>

class QObject;

// Audio input devices, read from PipeWire (pw-dump). KPipeWire records "the
// default input"; to use another device Kapture moves its own microphone
// stream there afterwards, the way volume controls do: by setting the
// stream's target.object in the default metadata, which WirePlumber follows.
// Everything runs asynchronously; callbacks are dropped with their context.
namespace AudioDevices
{
// [{ value: node.name, text: description }], sorted by description; empty
// when PipeWire's tools are missing.
void inputs(QObject *context, std::function<void(const QVariantList &)> done);
// Moves this process's microphone stream to the input named nodeName.
// done(false) while the stream does not exist yet.
void moveOwnMicrophone(const QString &nodeName, QObject *context, std::function<void(bool)> done);
}

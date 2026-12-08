#include "platform/AppImage.h"

namespace familiar::platform {
namespace {

// Set once, before any other thread starts (see leaveAppImageEnvironment).
QString &startedAppImage()
{
    static QString path;
    return path;
}

} // namespace

void leaveAppImageEnvironment()
{
    if (!qEnvironmentVariableIsSet("APPIMAGE"))
        return;
    startedAppImage() = qEnvironmentVariable("APPIMAGE");
    for (const char *name : {"APPIMAGE", "APPDIR", "OWD", "ARGV0"})
        qunsetenv(name);
}

QString appImagePath()
{
    return startedAppImage();
}

} // namespace familiar::platform

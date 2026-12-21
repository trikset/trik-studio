#force as a shared library
DEFINES += QSLOG_IS_SHARED_LIBRARY

CONFIG(future_build_without_runtime) {
    include(qslog/QsLogSharedLibrary.pro)
} else {
    include($$PWD/../../plugins/robots/thirdparty/trikRuntime/trikRuntime/qslog/qslog/QsLogSharedLibrary.pro)
}
unset(VERSION)
unset(DESTDIR)
unset(MOC_DIR)
unset(OBJECTS_DIR)

TARGET=trikQsLog
VERSION=
#do not add a version major number to a name of dll
CONFIG += skip_target_version_ext
include(../../global.pri)
LIBS -= -ltrikQsLog

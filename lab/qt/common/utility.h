#pragma once
#include <QString>
#include <memory>
#include <windows.h>
namespace OCC { namespace Utility {
struct HandleDeleter { typedef HANDLE pointer; void operator()(HANDLE h) const { if (h != INVALID_HANDLE_VALUE) ::CloseHandle(h); } };
using UniqueHandle = std::unique_ptr<HANDLE, HandleDeleter>;
inline QString formatWinError(long c) { return QStringLiteral("erro %1").arg(static_cast<unsigned long>(c)); }
} }

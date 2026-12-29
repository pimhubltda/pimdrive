#pragma once
namespace OCC { struct Logger { static Logger *instance() { static Logger l; return &l; } void setLogFlush(bool) {} void setLogDebug(bool) {} }; }

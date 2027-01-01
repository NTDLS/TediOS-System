////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNEL_UACPI_H_
#define _KERNEL_UACPI_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The headers of uACPI (Common/Uacpi), for the C++ files of the kernel, which include them through this one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

//uACPI includes stdarg.h of the compiler, which defines these the same way as VAList.H.
#undef va_start
#undef va_end
#undef va_arg
#undef va_copy

//C++98 does not have it. The same checks are made when the C files of uACPI are compiled.
#define static_assert(expr, msg)

#include <uacpi/event.h>
#include <uacpi/kernel_api.h>
#include <uacpi/namespace.h>
#include <uacpi/notify.h>
#include <uacpi/osi.h>
#include <uacpi/opregion.h>
#include <uacpi/resources.h>
#include <uacpi/sleep.h>
#include <uacpi/uacpi.h>
#include <uacpi/utilities.h>
//Not part of what uACPI offers, and its header does not compile as C++: the only way to take a program out, see AcpiSystem.cpp.
extern "C" {
uacpi_status uacpi_namespace_write_lock(void);
uacpi_status uacpi_namespace_write_unlock(void);
uacpi_status uacpi_namespace_node_uninstall(uacpi_namespace_node *node);
}

#undef static_assert

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A note in each application and library, which says for which version of TightOS it was built. The kernel only loads one for its Major version and at
        most its Minor version, see Version.h. "readelf -n" displays it, together with the build ID that the linker makes. See ELFNOTE in Elf.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Elf.h"
#include "../Version.h"

#define TEXT_OF(Value)		#Value
#define VALUE_OF(Macro)		TEXT_OF(Macro)

//Assembly, because the compiler can not make a section with this type.
__asm__(
	".pushsection .note.tightos, \"a\", @note\n"
	".balign 4\n"
	".long 8, 8, " VALUE_OF(ELFNOTE_VERSION) "\n"	//The size of the name, the size of the version, and the type.
	".asciz \"" ELFNOTE_TIGHTOS "\"\n"
	".balign 4\n"
	".long " VALUE_OF(TIGHTOS_ABI_MAJOR) ", " VALUE_OF(TIGHTOS_ABI_MINOR) "\n"
	".popsection");

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FrozenTest: runs the applications in \Tests\Frozen, which were built for an earlier TightOS and are never built again. It passes when all of them
        do, see Documentation\Kernel\Compatibility.md. FrozenForms needs a desktop.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/String.H"
#include "Common/sprintf.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
extern "C" int ApplicationMain(void)
{
	const char *sNames[] = { "FrozenConsole", "FrozenSystem", "FrozenForms" };
	const uint uNames = sizeof(sNames) / sizeof(sNames[0]);
	const char cDisk = GetApplicationPath()[0];
	uint uFailed = 0;
	for(uint uAt = 0; uAt < uNames; uAt++)
	{
		char sPath[APPLICATION_MAX_PATH];
		snprintf(sPath, sizeof(sPath), "%c:\\Tests\\Frozen\\%s.bxe", cDisk, sNames[uAt]);
		int iExitCode = 0;
		const uint uResult = RunApplication(sPath, "", &iExitCode);
		if(uResult != PROCESS_EXITED || iExitCode != 0)
		{
			uFailed++;
			printf("%s: %s\n", sNames[uAt], uResult == PROCESS_EXITED ? "failed" : StartErrorText(uResult));
		}
	}
	printf("FrozenTest: %u of %u passed\n", uNames - uFailed, uNames);
	return (int)uFailed;
}

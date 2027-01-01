////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUPEDITOR_EDITORFORM_H_
#define _SETUPEDITOR_EDITORFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    EditorForm: the form of EditorForm.form.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/Forms/FileDialog.h"
#include "../../../Common/Forms/TextFile.h"
#include "../../../Common/FileTools/FileJob.h"
#include "../../../Common/Text/TextParser.h"
#include "../../../Common/Setup/Setup.h"
#include "EditorFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class EditorForm : public EditorFormDesign {
public:
	EditorForm(void);
	void Start(const char *sFile);

protected:
	virtual void OnNew(Component *pSender);
	virtual void OnOpen(Component *pSender);
	virtual void OnSave(Component *pSender);
	virtual void OnCompile(Component *pSender);
	virtual void OnRun(Component *pSender);
	virtual void OnMessage(Component *pSender);
	virtual bool OnClosing(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void OnChanged(Component *pSender);
	void New(void);
	void ClearOutput(void);
	const char *FileName(void);
	void UpdateTitle(void);
	void Load(const char *sFile);
	bool Save(void);
	bool AskToSave(void);
	bool Compile(char *sOutput);
	char sPath[APPLICATION_MAX_PATH];	//Of the script, "" until it is saved.
	char sLast[SETUP_WHY_SIZE + 16];	//The last message.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

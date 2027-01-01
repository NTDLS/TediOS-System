////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMTEST_CONTROLSFORM_H_
#define _FORMTEST_CONTROLSFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ControlsForm: the form of ControlsForm.form.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "ControlsFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ControlsForm : public ControlsFormDesign {
public:
	ControlsForm(void);

private:
	void Log(const char *sWhat);
	void OnTick(Component *pSender);
	void OnShowProgress(Component *pSender);
	void OnEnableList(Component *pSender);
	void OnColor(Component *pSender);
	void OnListSelect(Component *pSender);
	void OnListDrag(Component *pSender);
	void OnTreeDragOver(Component *pSender);
	void OnTreeDrop(Component *pSender);
	void OnDropMove(Component *pSender);
	void OnDropCopy(Component *pSender);
	void Dropped(const char *sHow);
	void OnListActivate(Component *pSender);
	void OnTreeSelect(Component *pSender);
	void OnTreeExpand(Component *pSender);
	void OnMessage(Component *pSender);
	void OnQuestion(Component *pSender);
	void OnInput(Component *pSender);
	void OnOpen(Component *pSender);
	void OnSave(Component *pSender);
	void OnToggleStatus(Component *pSender);
	void OnClose(Component *pSender);
	TreeNode *Later;
	TreeNode *DropNode;			//Where the right button dropped, while its menu is open.
	uint uTicks;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

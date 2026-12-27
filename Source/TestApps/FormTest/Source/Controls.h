////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMTEST_CONTROLS_H_
#define _FORMTEST_CONTROLS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The second test form of FORMTEST: every control of phases 4 and 5. A menu bar with shortcuts, check boxes, a combo
        box, a progress bar, a list, a tree that fills a part when it is opened, a status bar, and the dialogs.
        What happens is printed, for the serial log. The list and the tree select more than one item, and the items
        of the list can be dragged onto the tree with either button: Ctrl copies, Shift moves, the right button asks.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "ControlsFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LIST_ITEMS		30

class ControlsForm : public ControlsFormDesign {
public:
	ControlsForm(void)
	{
		this->uTicks = 0;
		for(int iItem = 1; iItem <= LIST_ITEMS; iItem++)
		{
			char sItem[16];
			snprintf(sItem, sizeof(sItem), "Item %d", iItem);
			const int iIndex = this->List.Add(sItem, NULL, (iItem % 5) ? ICON_FILE : ICON_DIRECTORY);
			snprintf(sItem, sizeof(sItem), "%d", iItem * 10);
			this->List.SetItemDetail(iIndex, sItem);
		}
		TreeNode *pFruits = this->Tree.Add("Fruits", NULL, ICON_DIRECTORY);
		pFruits->Add("Apple", NULL, ICON_FILE);
		pFruits->Add("Banana", NULL, ICON_FILE);
		pFruits->Add("Cherry", NULL, ICON_FILE);
		pFruits->Expand();
		this->Later = this->Tree.Add("Vegetables", NULL, ICON_DIRECTORY);
		this->DropNode = NULL;
		this->Later->SetHasChildren(true);
		this->Tree.Add("Nuts", NULL, ICON_DIRECTORY)->Add("Walnut", NULL, ICON_FILE);
	}

private:
	void Log(const char *sWhat)
	{
		printf("FormTest %u: %s\n", GetProcessId(), sWhat);
		this->Status.SetText(sWhat);
	}

	void OnTick(Component *pSender)
	{
		this->uTicks++;
		this->Progress.SetValue((this->uTicks * 2) % 101);
		SystemTime Time;
		GetTime(&Time);
		char sTime[PREFERENCES_TEXT_SIZE];
		Application::Prefs()->FormatTime(&Time, true, sTime, sizeof(sTime));
		this->Status.SetPanelText(this->TimePanel, sTime);
	}

	void OnShowProgress(Component *pSender)
	{
		this->Progress.SetVisible(this->ShowProgress.Checked());
		this->Log(this->ShowProgress.Checked() ? "progress displayed" : "progress hidden");
	}

	void OnEnableList(Component *pSender)
	{
		this->List.SetEnabled(this->EnableList.Checked());
		this->Log(this->EnableList.Checked() ? "list enabled" : "list disabled");
	}

	void OnColor(Component *pSender)
	{
		static const uint gColors[4] = { COLOR_PARENT, RGB(250, 215, 215), RGB(215, 245, 215), RGB(210, 225, 250) };
		const int iColor = this->Colors.SelectedIndex();
		this->Options.SetBackColor(gColors[(iColor >= 0 && iColor < 4) ? iColor : 0]);
		this->Options.Invalidate();
		char sText[48];
		snprintf(sText, sizeof(sText), "color %s", this->Colors.SelectedText());
		this->Log(sText);
	}

	void OnListSelect(Component *pSender)
	{
		char sText[64];
		snprintf(sText, sizeof(sText), "list %s, %d selected", this->List.SelectedText(), this->List.SelectedCount());
		this->Log(sText);
	}

	void OnListDrag(Component *pSender)
	{
		this->DoDragDrop(&this->List);
	}

	void OnTreeDragOver(Component *pSender)
	{
		const uint uModifiers = this->DragModifiers();
		this->SetDragEffect(!this->Tree.DropNode() ? DRAG_NONE : (uModifiers & KEYMOD_CTRL) ? DRAG_COPY : DRAG_MOVE);
	}

	void OnTreeDrop(Component *pSender)
	{
		this->DropNode = this->Tree.DropNode();
		if(this->DragButton() == MOUSEBUTTON_RIGHT)
		{
			this->DropMenu.Show(&this->Tree, this->DragX(), this->DragY());
			return;
		}
		this->Dropped(this->DragEffect() == DRAG_COPY ? "copied" : "moved");
	}

	void OnDropMove(Component *pSender)
	{
		this->Dropped("moved");
	}

	void OnDropCopy(Component *pSender)
	{
		this->Dropped("copied");
	}

	void Dropped(const char *sHow)
	{
		char sText[64];
		snprintf(sText, sizeof(sText), "%d items %s to %s", this->List.SelectedCount(), sHow, this->DropNode->Text());
		this->Log(sText);
	}

	void OnListActivate(Component *pSender)
	{
		char sText[48];
		snprintf(sText, sizeof(sText), "You opened %s.", this->List.SelectedText());
		this->Log("list activated");
		MessageBox::Show(this, sText, "List", MB_OK, ICON_INFORMATION);
	}

	void OnTreeSelect(Component *pSender)
	{
		TreeNode *pNode = this->Tree.SelectedNode();
		char sText[64];
		snprintf(sText, sizeof(sText), "tree %s, %d selected", pNode ? pNode->Text() : "none", this->Tree.SelectedCount());
		this->Log(sText);
	}

	void OnTreeExpand(Component *pSender)
	{
		TreeNode *pNode = this->Tree.ExpandingNode();
		if(pNode == this->Later && !pNode->FirstChild())
		{
			pNode->Add("Carrot", NULL, ICON_FILE);
			pNode->Add("Pea", NULL, ICON_FILE);
			pNode->Add("Potato", NULL, ICON_FILE);
			this->Log("tree filled Vegetables");
		}
	}

	void OnMessage(Component *pSender)
	{
		this->Log("message");
		MessageBox::Show(this, "This is a message box. It waits until OK is clicked, and the form behind it takes no "
			"input meanwhile. Long lines are wrapped.", "Message", MB_OK, ICON_INFORMATION);
		this->Log("message closed");
	}

	void OnQuestion(Component *pSender)
	{
		const int iResult = MessageBox::Show(this, "Do you like it?", "Question", MB_YESNOCANCEL, ICON_QUESTION);
		this->Log((iResult == DIALOG_YES) ? "answer yes" : (iResult == DIALOG_NO) ? "answer no" : "answer cancel");
	}

	void OnInput(Component *pSender)
	{
		char sName[40] = "Ada";
		if(InputBox::Show(this, "Input", "What is your name?", sName, sizeof(sName)))
		{
			char sText[64];
			snprintf(sText, sizeof(sText), "input %s", sName);
			this->Log(sText);
		}
		else{
			this->Log("input cancelled");
		}
	}

	void OnOpen(Component *pSender)
	{
		OpenFileDialog Dialog;
		if(Dialog.ShowDialog(this) == DIALOG_OK)
		{
			char sText[APPLICATION_MAX_PATH + 8];
			snprintf(sText, sizeof(sText), "open %s", Dialog.FileName());
			this->Log(sText);
		}
		else{
			this->Log("open cancelled");
		}
	}

	void OnSave(Component *pSender)
	{
		SaveFileDialog Dialog;
		Dialog.SetFileName("New.txt");
		if(Dialog.ShowDialog(this) == DIALOG_OK)
		{
			char sText[APPLICATION_MAX_PATH + 8];
			snprintf(sText, sizeof(sText), "save %s", Dialog.FileName());
			this->Log(sText);
		}
		else{
			this->Log("save cancelled");
		}
	}

	void OnToggleStatus(Component *pSender)
	{
		const bool bShow = !this->StatusItem->Checked();
		this->StatusItem->SetChecked(bShow);
		this->Status.SetVisible(bShow);
		printf("FormTest %u: status bar %s\n", GetProcessId(), bShow ? "displayed" : "hidden");
	}

	void OnClose(Component *pSender)
	{
		this->Log("controls closed");
		this->Close();
	}

	TreeNode *Later;
	TreeNode *DropNode;			//Where the right button dropped, while its menu is open.
	uint uTicks;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PATHBAR_H_
#define _FORMS_PATHBAR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PathBar: a path, as in the Explorer of Windows 7. Each directory in it can be clicked, and Chosen is raised: Target() is the path
        that was asked for. The application goes there and calls SetPath(). Of a long path the first directories are behind "<<", in a menu.

        this->Path.SetPath("C:\\Files\\Music");
        this->Path.Chosen.Add(this, &MainForm::OnPath);		//Navigate(this->Path.Target()), then this->Path.EndEdit().

    A click at the right of the path, or Edit(), turns it into a text box to type another one. While typing, a list displays the paths that
        were given to AddRecent(), and the directories that start like what is typed. Up and Down choose one, Tab completes it, so that the
        directories in it are listed, and Enter raises Chosen. Escape closes the list, and then ends the typing: Cancelled is raised.

    The PathBar does not keep the recent paths after the application ends: that is for the application, with RecentCount() and Recent().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "ListBox.h"
#include "Menu.h"
#include "TextBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PATHBAR_MAX_PATH		512		//With the zero at the end.
#define PATHBAR_MAX_PARTS		64		//Directories in a path.
#define PATHBAR_RECENT			20		//Paths that AddRecent() keeps.

class PathBar;

//The text box of a PathBar: the keys for the list go to the bar first.
class PathBarEdit : public TextBox {
public:
	PathBarEdit(PathBar *pBar);

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnLostFocus(void);

private:
	PathBar *pBar;
	void *pReserved[2];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PathBar : public Control {
public:
	virtual const char *TypeName(void) { return "PathBar"; }
	PathBar(void);
	virtual ~PathBar(void);

	void SetPath(const char *sPath);			//A complete one, like "C:\Files". While the user types, the text stays.
	const char *Path(void) { return this->sPath; }
	const char *Target(void) { return this->sTarget; }	//What Chosen asks for: of a click a complete path, of the keys what was typed.

	void Edit(void);							//The text box, with the path selected.
	void EndEdit(void);							//The directories again.
	bool Editing(void) { return this->bEditing; }

	void SetShowHidden(bool bShow) { this->bShowHidden = bShow; }	//Hidden directories are listed while typing.
	void AddRecent(const char *sPath);			//The first one now. The oldest one goes when there are PATHBAR_RECENT.
	int RecentCount(void) { return this->iRecent; }
	void ClearRecent(void);					//Forgets the paths of AddRecent().
	const char *Recent(int iIndex);				//The newest is 0. "" if there is no such one.

	EventHandler Chosen;
	EventHandler Cancelled;						//The user ended the typing with Escape.

protected:
	virtual void OnDescribe(FormDescription *pOut);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);

private:
	friend class PathBarEdit;

	PathBar(const PathBar &);
	PathBar &operator=(const PathBar &);

	bool HandleKey(const KEYPRESS *pKey);		//Of the text box.
	void LostFocus(void);
	void Arrange(void);							//Where the directories are.
	void PartLabel(int iPart, char *sOut);
	void PartPath(int iPart, char *sOut);		//The complete path up to and with that directory.
	int PartAt(int iX);							//-2 for "<<", -1 for none.
	void SetHot(int iPart);
	void Choose(const char *sPath);
	void ShowList(void);						//What fits what is typed.
	void HideList(void);
	bool ListShown(void);
	void Suggest(const char *sPath);
	void ListDirectories(const char *sTyped);
	void TakeRow(int iRow);						//Puts it in the text box.
	void OnTyped(Component *pSender);
	void OnListClick(Component *pSender);
	void OnMenu(Component *pSender);

	PathBarEdit Editor;
	ListBox List;				//Added to the form while it is displayed, on top of the other controls.
	ContextMenu Hidden;			//The directories behind "<<".

	char sPath[PATHBAR_MAX_PATH];
	char sTarget[PATHBAR_MAX_PATH];
	int iParts;
	int iFirst;					//The first directory that is displayed.
	int iHot;
	int PartEnd[PATHBAR_MAX_PARTS];		//The length of the path of each directory.
	int PartLeft[PATHBAR_MAX_PARTS];
	int PartWidth[PATHBAR_MAX_PARTS];
	bool bEditing;
	bool bSetting;				//The text box is changed by the bar, not by the user.
	bool bShowHidden;
	char *pRecent[PATHBAR_RECENT];
	int iRecent;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedPathBar1(void);
	virtual void ReservedPathBar2(void);

private:
	void *pReserved[8];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

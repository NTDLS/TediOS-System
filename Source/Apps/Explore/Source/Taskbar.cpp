////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_TASKBAR_CPP_
#define _DESKTOP_TASKBAR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The taskbar of Desktop, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Resources.h"
#include "Desktop.h"
#include "Common/Trash/Trash.h"
#include "Common/FileTools/FilePropertiesForm.h"
#include "Common/Forms/RecentItems.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BUTTON_TOP			4
#define BUTTON_HEIGHT		(TASKBAR_HEIGHT - 2 * BUTTON_TOP)
#define TASK_WIDTH			40
#define TASKBAR_ICON_SIZE	24
#define SHORTCUT_WIDTH		32
#define TRAY_WIDTH			22
#define MENU_INTERVAL		2000	//Milliseconds between looks at the files of the menu.
#define CLOCK_WIDTH			80		//Wider if the format of the time needs it.
#define CLOCK_MARGIN		8
#define BUTTON_PADDING		10		//At the left and the right of the title.
#define ICON_WIDTH			(FORM_ICON_SIZE + 6)	//Before the title.
#define MINIMIZED_OPACITY	140		//Of 255, for its icon.
#define MAX_BUTTON_WIDTH	200		//Longer titles are cut off.
#define MIN_BUTTON_WIDTH	24
#define GAP					4

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

IconButton::IconButton(void)
{
	this->pIcon = NULL;
	this->iMarginLeft = 0;
	this->iMarginBottom = 0;
	this->SetTabStop(false);
}

void IconButton::SetIcon(const Image *pIcon)
{
	this->pIcon = pIcon;
	this->Invalidate();
}

//Where the button is drawn stays the same when its bounds grow by the margin.
void IconButton::SetHitMargin(int iLeft, int iBottom)
{
	this->iMarginLeft = iLeft;
	this->iMarginBottom = iBottom;
	this->Invalidate();
}

void IconButton::OnMouseDown(const MOUSEEVENT *pMouse)
{
	Button::OnMouseDown(pMouse);
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		this->Press.Raise(this);
	}
}

ContextMenu *IconButton::ClickMenu(void)
{
	this->MenuWanted.Raise(this);
	return Button::ClickMenu();
}

void IconButton::PaintBack(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_TASKBAR);
	pPainter->FillRect(this->iMarginLeft, 0, this->iWidth - this->iMarginLeft, this->iHeight - this->iMarginBottom,
		this->IsPressed() ? COLOR_TASKBAR_PRESSED : this->IsMouseOver() ? COLOR_TASKBAR_HOT : COLOR_TASKBAR);
}

void IconButton::OnPaint(Painter *pPainter)
{
	if(!this->pIcon)
	{
		Button::OnPaint(pPainter);
		return;
	}
	this->PaintBack(pPainter);
	pPainter->DrawImage(Rect(this->iMarginLeft + (this->iWidth - this->iMarginLeft - TASKBAR_ICON_SIZE) / 2,
		(this->iHeight - this->iMarginBottom - TASKBAR_ICON_SIZE) / 2, TASKBAR_ICON_SIZE, TASKBAR_ICON_SIZE), this->pIcon);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TrayButton::TrayButton(void)
{
	this->uForm = 0;
	this->uTray = 0;
	this->sTip[0] = '\0';
	this->iPointerX = 0;
	this->SetTabStop(false);
}

void TrayButton::Update(const SYSFORMINFO *pInfo)
{
	if(this->uForm == pInfo->uForm && this->uTray == pInfo->uTray)
	{
		return;
	}
	SYSTRAYICON Tray;
	if(!Desktop::GetTray(pInfo->uForm, &Tray))
	{
		return;
	}
	const bool bText = this->uForm != pInfo->uForm || strcmp(this->sTip, Tray.sText) != 0;
	this->uForm = pInfo->uForm;
	this->uTray = pInfo->uTray;
	if(this->Icon.Create(FORM_ICON_SIZE, FORM_ICON_SIZE))
	{
		memcpy(this->Icon.Pixels(), Tray.uPixels, sizeof(Tray.uPixels));
	}
	snprintf(this->sTip, sizeof(this->sTip), "%s", Tray.sText);
	if(bText && this->Tip.IsShown())
	{
		this->Tip.Show(this, Rect(0, 0, this->iWidth, this->iHeight), this->sTip);
	}
	this->Invalidate();
}

void TrayButton::Send(uint uWhat)
{
	Form *pForm = this->FindForm();
	(void)Desktop::ClickTray(this->uForm, uWhat, pForm->Left() + this->FormX() + this->iPointerX, pForm->Top() + this->FormY());
}

void TrayButton::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight,
		this->IsPressed() ? COLOR_TASKBAR_PRESSED : this->IsMouseOver() ? COLOR_TASKBAR_HOT : COLOR_TASKBAR);
	pPainter->DrawImage((this->iWidth - FORM_ICON_SIZE) / 2, (this->iHeight - FORM_ICON_SIZE) / 2, &this->Icon);
}

void TrayButton::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->iPointerX = pMouse->iX;
	this->Tip.Hide();
	Button::OnMouseDown(pMouse);
}

void TrayButton::OnMouseMove(const MOUSEEVENT *pMouse)
{
	this->iPointerX = pMouse->iX;
	if(!pMouse->uButtons && !this->Tip.IsShown())
	{
		this->Tip.Show(this, Rect(0, 0, this->iWidth, this->iHeight), this->sTip);
	}
	Button::OnMouseMove(pMouse);
}

void TrayButton::OnMouseUp(const MOUSEEVENT *pMouse)
{
	const bool bInside = pMouse->iX >= 0 && pMouse->iX < this->iWidth && pMouse->iY >= 0 && pMouse->iY < this->iHeight;
	this->iPointerX = pMouse->iX;
	Button::OnMouseUp(pMouse);
	if(bInside && (pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		this->Send(TRAY_CLICK);
	}
	else if(bInside && (pMouse->uChanged & MOUSEBUTTON_RIGHT))
	{
		this->Send(TRAY_MENU);
	}
}

void TrayButton::OnMouseLeave(void)
{
	this->Tip.Hide();
	Button::OnMouseLeave();
}

void TrayButton::OnDoubleClick(void)
{
	this->Send(TRAY_DOUBLECLICK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

TaskButton::TaskButton(void)
{
	this->uForm = 0;
	this->uState = FORMSTATE_HIDDEN;
	this->bActive = false;
	this->uIcon = 0;
	this->SetTabStop(false);
}

void TaskButton::Update(const SYSFORMINFO *pInfo)
{
	if(this->uForm != pInfo->uForm || this->uIcon != pInfo->uIcon)
	{
		if(!pInfo->uIcon || !this->Icon.Create(FORM_ICON_SIZE, FORM_ICON_SIZE) || !Desktop::GetIcon(pInfo->uForm, this->Icon.Pixels()))
		{
			this->Icon.Clear();
		}
		this->uIcon = pInfo->uIcon;
		this->Invalidate();
	}
	if(this->uForm != pInfo->uForm || this->uState != pInfo->uState || this->bActive != pInfo->bActive)
	{
		this->uForm = pInfo->uForm;
		this->uState = pInfo->uState;
		this->bActive = pInfo->bActive;
		this->Invalidate();
	}
	this->SetText(pInfo->sTitle);
}

ContextMenu *TaskButton::ClickMenu(void)
{
	this->MenuWanted.Raise(this);
	return Button::ClickMenu();
}

int TaskButton::NeededWidth(void)
{
	return Painter::TextWidth(this->Text()) + ICON_WIDTH + 2 * BUTTON_PADDING;
}

void TaskButton::OnPaint(Painter *pPainter)
{
	//Flat, like the icons beside it. The line at the bottom is for each open form, and bright for the active one.
	const bool bHot = this->IsMouseOver();
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight,
		(this->bActive && bHot) ? COLOR_TASKBAR_PRESSED : (this->bActive || bHot) ? COLOR_TASKBAR_HOT : COLOR_TASKBAR);
	pPainter->FillRect(0, this->iHeight - 2, this->iWidth, 2, this->bActive ? COLOR_SELECT : COLOR_TASKBAR_LINE);
	const bool bMinimized = this->uState == FORMSTATE_MINIMIZED;
	const int iIcon = (this->iWidth < MIN_BUTTON_WIDTH + BUTTON_PADDING) ? (this->iWidth - FORM_ICON_SIZE) / 2 : BUTTON_PADDING;
	if(this->Icon.Pixels())
	{
		pPainter->DrawImage(iIcon, (this->iHeight - FORM_ICON_SIZE) / 2, &this->Icon, bMinimized ? MINIMIZED_OPACITY : 255);
	}
	else{
		pPainter->DrawIcon(iIcon, (this->iHeight - ICON_SIZE) / 2, ICON_APPLICATION);
	}
	pPainter->DrawTextFit(BUTTON_PADDING + ICON_WIDTH, (this->iHeight - Painter::LineHeight()) / 2, this->Text(),
		bMinimized ? COLOR_TASKBAR_DIM : COLOR_TASKBAR_TEXT, this->iWidth - ICON_WIDTH - 2 * BUTTON_PADDING);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Taskbar::Taskbar(void)
	: Run(this), Center(this, &Status), NetworkPopup(this)
{
	this->uTrayCount = 0;
	this->uButtonCount = 0;
	this->uProcessCount = 0;
	this->uRecordedCount = 0;
	this->uShortcutCount = 0;
	this->pShortcutEntries = NULL;
	this->uShortcutEntries = 0;
	this->uShortcutSignature = 0;
	this->bOpening = false;
	this->uHiddenCount = 0;

	this->SetBorderStyle(FORMBORDER_NONE);
	this->SetLayer(FORM_TOPMOST);
	this->SetShowInTaskbar(false);
	this->SetCanActivate(false);
	this->SetCanClose(false);
	this->SetMinimumSize(1, 1);
	this->SetText("Taskbar");
	this->SetBackColor(COLOR_TASKBAR);

	this->Task.SetText("Task");
	this->Task.SetIcon(Resources::TaskButton.GetImage());
	//It reaches to the corner of the screen, so that the mouse can be pushed there and clicked.
	this->Task.SetHitMargin(GAP, BUTTON_TOP);
	this->Task.SetBounds(0, BUTTON_TOP, GAP + TASK_WIDTH, TASKBAR_HEIGHT - BUTTON_TOP);
	this->Task.Press.Add(this, &Taskbar::OnTask);
	this->TaskMenu.Chosen.Add(this, &Taskbar::OnMenuChosen);
	this->Task.SetAllowDropFiles(true);
	this->Task.DragOver.Add(this, &Taskbar::OnTaskOver);
	this->Task.DragDrop.Add(this, &Taskbar::OnTaskDrop);
	this->Add(&this->Task);
	this->MakeMenus(); //Before the buttons that use them.

	this->Status.SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
	this->Status.Click.Add(this, &Taskbar::OnStatus);
	this->Status.Changed.Add(this, &Taskbar::OnStatusChanged);
	this->Status.MenuWanted.Add(this, &Taskbar::OnNetworkMenu);
	this->Status.SetContextMenu(&this->NetworkMenu);
	this->Status.Volume.Restore();
	(void)this->Status.Update(); //Later changes of the battery come with OnPowerChanged().
	this->Add(&this->Status);

	this->Clock.SetAutoSize(false);
	this->Clock.SetTextAlign(TEXTALIGN_CENTER);
	this->Clock.SetForeColor(COLOR_TASKBAR_TEXT);
	this->iClockWidth = CLOCK_WIDTH;
	this->Clock.SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
	this->Add(&this->Clock);
	this->LoadShortcuts();

	this->Ticker.Tick.Add(this, &Taskbar::OnTick);
	this->Ticker.Start();
	this->MenuChecker.SetInterval(0); //The first time as soon as the desktop is on the screen.
	this->MenuChecker.Tick.Add(this, &Taskbar::OnCheckMenu);
	this->MenuChecker.Start();
	this->UpdateClock();
}

Taskbar::~Taskbar(void)
{
	this->Status.Volume.Save();
	this->FreeShortcuts();
	this->SetButtonCount(0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_TASKBAR);
	pPainter->FillRect(0, 0, this->iWidth, 1, COLOR_TASKBAR_LINE);
}

//It is outside of the work area.
void Taskbar::OnScreenSize(void)
{
	this->SetBounds(0, Application::DesktopHeight() - TASKBAR_HEIGHT, Application::DesktopWidth(), TASKBAR_HEIGHT);
	this->PlaceRight();
	this->Refresh();
}

void Taskbar::OnFontChanged(void)
{
	Form::OnFontChanged();
	this->PlaceRight();
	this->PlaceButtons(); //The titles have another width.
}

void Taskbar::OnDesktopChanged(uint uForm)
{
	this->Refresh();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::Started(uint uProcessId)
{
	if(uProcessId && this->uProcessCount < MAX_PROCESSES && !this->IsStarted(uProcessId))
	{
		this->uProcesses[this->uProcessCount++] = uProcessId;
	}
	this->Refresh();
}

bool Taskbar::IsStarted(uint uProcessId)
{
	for(uint uIndex = 0; uIndex < this->uProcessCount; uIndex++)
	{
		if(this->uProcesses[uIndex] == uProcessId)
		{
			return true;
		}
	}
	return false;
}

//Once for each process that gets a button, whoever started it.
void Taskbar::RecordStarted(uint uProcessId)
{
	for(uint uIndex = 0; uIndex < this->uRecordedCount; uIndex++)
	{
		if(this->uRecorded[uIndex] == uProcessId)
		{
			return;
		}
	}
	if(uProcessId == GetProcessId())
	{
		return;
	}
	if(this->uRecordedCount == MAX_PROCESSES)
	{
		//The oldest is forgotten.
		memmove(this->uRecorded, this->uRecorded + 1, (MAX_PROCESSES - 1) * sizeof(this->uRecorded[0]));
		this->uRecordedCount--;
	}
	this->uRecorded[this->uRecordedCount++] = uProcessId;

	const uint uMax = 256;
	PROCESSINFO *pProcesses = (PROCESSINFO *)malloc(uMax * sizeof(PROCESSINFO));
	if(!pProcesses)
	{
		return;
	}
	uint uCount = ListProcesses(pProcesses, uMax);
	uCount = (uCount > uMax) ? uMax : uCount;
	for(uint uProcess = 0; uProcess < uCount; uProcess++)
	{
		if(pProcesses[uProcess].uId == uProcessId)
		{
			RecentItems::AddApplication(pProcesses[uProcess].sPath);
			this->TaskMenu.Opened(pProcesses[uProcess].sPath);
			break;
		}
	}
	free(pProcesses);
}

//An application with forms starts as it is. Everything else is for Cmd, which keeps its form until a key is pressed, at the root of the disk.
void Taskbar::RunCommand(const char *sText)
{
	char sWord[APPLICATION_MAX_PATH] = "";
	char sPath[APPLICATION_MAX_PATH];
	char sError[2 * APPLICATION_MAX_PATH + 64];
	const char *sRest = sText;
	(void)NextArgument(&sRest, sWord, sizeof(sWord));
	while(*sRest == ' ')
	{
		sRest++;
	}
	const bool bForms = FindInstalledApplication(sWord, sPath) && IsFormApplication(sPath);
	if(!bForms && !FindInstalledApplication("Cmd", sPath))
	{
		MessageBox::Show(this, "There is no application \"Cmd\".", "Desktop", MB_OK, ICON_ERROR);
		return;
	}
	char sRoot[4];
	snprintf(sRoot, sizeof(sRoot), "%.2s\\", GetCurrentDirectory());
	uint uId = 0;
	const uint uResult = FileOpener::StartAside(sPath, bForms ? sRest : sText, &uId, (sRoot[0] != '\\') ? sRoot : NULL, true);
	if(uResult != PROCESS_EXITED)
	{
		snprintf(sError, sizeof(sError), "%s could not be started: it %s.", sPath, StartErrorText(uResult));
		MessageBox::Show(this, sError, "Desktop", MB_OK, ICON_ERROR);
		return;
	}
	this->Started(uId);
}

//Buttons are kept as long as they are needed: one can be in the middle of a click when the forms change.
void Taskbar::SetButtonCount(uint uCount)
{
	while(this->uButtonCount > uCount)
	{
		TaskButton *pButton = this->pButtons[--this->uButtonCount];
		this->Remove(pButton);
		delete pButton;
	}
	while(this->uButtonCount < uCount)
	{
		TaskButton *pButton = new TaskButton();
		pButton->Click.Add(this, &Taskbar::OnFormButton);
		pButton->MenuWanted.Add(this, &Taskbar::OnFormMenu);
		pButton->SetContextMenu(&this->FormMenu);
		this->pButtons[this->uButtonCount++] = pButton;
		this->Add(pButton);
	}
}

void Taskbar::Refresh(void)
{
	SYSFORMINFO Windows[MAX_FORMS];
	uint uCount = Desktop::List(Windows, MAX_FORMS);
	uCount = (uCount > MAX_FORMS) ? MAX_FORMS : uCount;

	//The forms that get a button, in the order they were made: they do not move around when one is activated.
	const SYSFORMINFO *pShown[MAX_TASK_BUTTONS];
	uint uShown = 0;
	for(uint uIndex = 0; uIndex < uCount && uShown < MAX_TASK_BUTTONS; uIndex++)
	{
		const SYSFORMINFO *pInfo = &Windows[uIndex];
		if(!(pInfo->uFlags & FORM_NOTASKBAR) && this->uProcessCount < MAX_PROCESSES && !this->IsStarted(pInfo->uProcessId)
			&& pInfo->uProcessId != GetProcessId())
		{
			this->uProcesses[this->uProcessCount++] = pInfo->uProcessId; //Whoever started it: also one from the shell, or a service.
		}
		if(!this->IsStarted(pInfo->uProcessId) || (pInfo->uFlags & FORM_NOTASKBAR) || pInfo->uState == FORMSTATE_HIDDEN)
		{
			continue;
		}
		uint uAt = uShown++;
		while(uAt > 0 && pShown[uAt - 1]->uForm > pInfo->uForm)
		{
			pShown[uAt] = pShown[uAt - 1];
			uAt--;
		}
		pShown[uAt] = pInfo;
	}

	for(uint uIndex = 0; uIndex < uShown; uIndex++)
	{
		this->RecordStarted(pShown[uIndex]->uProcessId);
	}
	this->RefreshTray(Windows, uCount);
	this->SetButtonCount(uShown);
	for(uint uIndex = 0; uIndex < uShown; uIndex++)
	{
		this->pButtons[uIndex]->Update(pShown[uIndex]);
	}
	this->PlaceButtons();
}

//In the order the forms were made, like the buttons: an icon does not move when another one changes.
void Taskbar::RefreshTray(const SYSFORMINFO *pForms, uint uCount)
{
	const SYSFORMINFO *pShown[MAX_TRAY_ICONS];
	uint uShown = 0;
	for(uint uIndex = 0; uIndex < uCount && uShown < MAX_TRAY_ICONS; uIndex++)
	{
		if(!pForms[uIndex].uTray)
		{
			continue;
		}
		uint uAt = uShown++;
		while(uAt > 0 && pShown[uAt - 1]->uForm > pForms[uIndex].uForm)
		{
			pShown[uAt] = pShown[uAt - 1];
			uAt--;
		}
		pShown[uAt] = &pForms[uIndex];
	}

	const bool bPlace = uShown != this->uTrayCount;
	while(this->uTrayCount > uShown)
	{
		TrayButton *pButton = this->pTray[--this->uTrayCount];
		this->Remove(pButton);
		delete pButton;
	}
	while(this->uTrayCount < uShown)
	{
		TrayButton *pButton = new TrayButton();
		pButton->SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
		this->pTray[this->uTrayCount++] = pButton;
		this->Add(pButton);
	}
	for(uint uIndex = 0; uIndex < uShown; uIndex++)
	{
		this->pTray[uIndex]->Update(pShown[uIndex]);
	}
	if(bPlace)
	{
		this->PlaceRight();
	}
}

//Each button is as wide as its title. Without room for all of them the widest ones get smaller first, so that short titles stay whole.
void Taskbar::PlaceButtons(void)
{
	const int iLeft = GAP + TASK_WIDTH + 2 * GAP;
	const int iRoom = this->Width() - this->iClockWidth - this->Status.NeededWidth() - (int)this->uShortcutCount * SHORTCUT_WIDTH
		- (int)this->uTrayCount * TRAY_WIDTH - GAP - iLeft;
	int iWidths[MAX_TASK_BUTTONS];
	int iLimit = MAX_BUTTON_WIDTH + 1;
	int iTotal;
	for(uint uIndex = 0; uIndex < this->uButtonCount; uIndex++)
	{
		const int iNeeded = this->pButtons[uIndex]->NeededWidth();
		iWidths[uIndex] = (iNeeded > MIN_BUTTON_WIDTH) ? iNeeded : MIN_BUTTON_WIDTH;
	}
	do
	{
		iLimit--;
		iTotal = 0;
		for(uint uIndex = 0; uIndex < this->uButtonCount; uIndex++)
		{
			iTotal += ((iWidths[uIndex] < iLimit) ? iWidths[uIndex] : iLimit) + GAP;
		}
	} while(iTotal > iRoom && iLimit > 1);

	int iX = iLeft;
	for(uint uIndex = 0; uIndex < this->uButtonCount; uIndex++)
	{
		const int iWidth = (iWidths[uIndex] < iLimit) ? iWidths[uIndex] : iLimit;
		this->pButtons[uIndex]->SetBounds(iX, BUTTON_TOP, iWidth, BUTTON_HEIGHT);
		iX += iWidth + GAP;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//An icon for each file of the directory Taskbar, at the left of the loudspeaker in the order of their names.
void Taskbar::LoadShortcuts(void)
{
	this->FreeShortcuts();
	char sDirectory[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_TASKBAR, sDirectory);
	this->uShortcutSignature = DesktopFiles::Signature(DESKTOP_TASKBAR);
	this->pShortcutEntries = DesktopFiles::ReadEntries(sDirectory, TASKBAR_ICON_SIZE, &this->uShortcutEntries);

	const uint uCount = (this->uShortcutEntries > MAX_SHORTCUTS) ? MAX_SHORTCUTS : this->uShortcutEntries;
	while(this->uShortcutCount < uCount)
	{
		DesktopEntry *pEntry = &this->pShortcutEntries[this->uShortcutCount];
		IconButton *pButton = new IconButton();
		pButton->SetText(pEntry->sLabel);
		pButton->SetIcon(pEntry->pIcon);
		pButton->SetTag(pEntry);
		pButton->SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
		pButton->Click.Add(this, &Taskbar::OnShortcut);
		pButton->MenuWanted.Add(this, &Taskbar::OnShortcutMenu);
		pButton->SetContextMenu(&this->ShortcutMenu);
		this->pShortcuts[this->uShortcutCount++] = pButton;
		this->Add(pButton);
	}
	this->PlaceRight();
}

void Taskbar::PlaceRight(void)
{
	const int iClock = this->Width() - this->iClockWidth;
	this->Clock.SetBounds(iClock, (TASKBAR_HEIGHT - Painter::LineHeight()) / 2, this->iClockWidth, Painter::LineHeight());
	const int iStatus = iClock - this->Status.NeededWidth();
	this->Status.SetBounds(iStatus, BUTTON_TOP, this->Status.NeededWidth(), BUTTON_HEIGHT);
	const int iTray = iStatus - (int)this->uTrayCount * TRAY_WIDTH;	//The right end of the shortcuts.
	for(uint uIndex = 0; uIndex < this->uTrayCount; uIndex++)
	{
		this->pTray[uIndex]->SetBounds(iTray + (int)uIndex * TRAY_WIDTH, BUTTON_TOP, TRAY_WIDTH, BUTTON_HEIGHT);
	}
	for(uint uIndex = 0; uIndex < this->uShortcutCount; uIndex++)
	{
		this->pShortcuts[uIndex]->SetBounds(iTray - (int)(this->uShortcutCount - uIndex) * SHORTCUT_WIDTH, BUTTON_TOP, SHORTCUT_WIDTH,
			BUTTON_HEIGHT);
	}
}

void Taskbar::FreeShortcuts(void)
{
	while(this->uShortcutCount > 0)
	{
		IconButton *pButton = this->pShortcuts[--this->uShortcutCount];
		this->Remove(pButton);
		delete pButton;
	}
	DesktopFiles::FreeEntries(this->pShortcutEntries);
	this->pShortcutEntries = NULL;
	this->uShortcutEntries = 0;
}

//The checks below then read everything again.
void Taskbar::ReadAgain(void)
{
	this->uShortcutSignature = 0;
	this->TaskMenu.Forget();
	this->CheckShortcuts();
	this->OnCheckMenu(this);
}

void Taskbar::CheckShortcuts(void)
{
	if(this->bOpening)
	{
		return;
	}
	for(uint uIndex = 0; uIndex < this->uShortcutCount; uIndex++)
	{
		if(this->pShortcuts[uIndex]->IsHeld())
		{
			return;
		}
	}
	if(DesktopFiles::Signature(DESKTOP_TASKBAR) != this->uShortcutSignature)
	{
		this->LoadShortcuts();
		this->Refresh(); //The buttons of the forms have more room now, or less.
	}
}

void Taskbar::OnShortcut(Component *pSender)
{
	if(this->bOpening)
	{
		return;
	}
	this->bOpening = true;
	DesktopFiles::Open((const DesktopEntry *)static_cast<IconButton *>(pSender)->Tag(), this, this);
	this->bOpening = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::OpenMenu(bool bSelectFirst)
{
	this->TaskMenu.Open(bSelectFirst);
}

void Taskbar::OnTask(Component *pSender)
{
	if(this->TaskMenu.IsOpen())
	{
		this->TaskMenu.Close();
	}
	else if(!this->TaskMenu.WasJustClosed()) //By this press.
	{
		this->OpenMenu(false);
	}
}

void Taskbar::ToggleMenu(void)
{
	if(this->TaskMenu.IsOpen())
	{
		this->TaskMenu.Close();
	}
	else{
		this->OpenMenu(true); //Ready for the arrow keys.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the menu at the start and when its files have changed, but not while it is used.
void Taskbar::OnCheckMenu(Component *pSender)
{
	this->MenuChecker.SetInterval(MENU_INTERVAL);
	if(!this->bOpening)
	{
		this->TaskMenu.Check();
	}
}

void Taskbar::OpenPath(const char *sPath)
{
	uint uId = 0;
	if(FileOpener::Open(sPath, NULL, this, &uId) && uId)
	{
		this->Started(uId);
	}
}

void Taskbar::OnTaskOver(Component *pSender)
{
	this->SetDragEffect(DRAG_LINK);
}

void Taskbar::OnTaskDrop(Component *pSender)
{
	//A copy: the message can stay until the next drag.
	PathList Dropped;
	Dropped.AddAll(this->DragFiles(), this->DragFileCount());
	for(uint uPath = 0; uPath < Dropped.Count(); uPath++)
	{
		if(!TaskPins::Pin(Dropped.Get(uPath)))
		{
			MessageBox::Show(NULL, "It could not be pinned: the Task menu is full, or its list can not be written.", "Pin to Task menu", MB_OK,
				ICON_ERROR);
			break;
		}
	}
}

void Taskbar::RenamePin(const char *sPath, const char *sName)
{
	char sNew[FILE_MAX_NAME];
	snprintf(sNew, sizeof(sNew), "%s", sName);
	if(!InputBox::Show(NULL, "Rename", "The name in the Task menu:", sNew, sizeof(sNew)))
	{
		return;
	}
	TaskPins *pPins = new TaskPins;
	pPins->Load();
	const int iPin = pPins->Find(sPath);
	if(iPin >= 0)
	{
		pPins->Rename((uint)iPin, sNew); //Empty: the name of the file again.
		if(!pPins->Save())
		{
			MessageBox::Show(NULL, FileSystem::LastErrorText(), "Not renamed", MB_OK, ICON_ERROR);
		}
	}
	delete pPins;
}

void Taskbar::OnMenuChosen(Component *pSender)
{
	char sPath[APPLICATION_MAX_PATH];
	//A copy: opening the menu again reads them again, also while this displays a message.
	DesktopEntry Entry;
	if(this->TaskMenu.Entry())
	{
		Entry = *this->TaskMenu.Entry();
	}
	const bool bBefore = this->bOpening;
	this->bOpening = true; //What was chosen has to stay until this is done.
	switch(this->TaskMenu.Command())
	{
		case TASKMENU_ENTRY:		DesktopFiles::Open(&Entry, this, this); break;
		case TASKMENU_RECENT_FILE:
		{
			uint uId = 0;
			char sFile[APPLICATION_MAX_PATH];
			snprintf(sFile, sizeof(sFile), "%s", this->TaskMenu.ChosenFile());
			if(FileOpener::OpenWith(Entry.sProgram, sFile, NULL, this, &uId) && uId)
			{
				this->Started(uId);
			}
			break;
		}
		case TASKMENU_COMMAND:		this->RunCommand(this->TaskMenu.ChosenFile()); break;
		case TASKMENU_PAGE:			this->OpenPreferences(this->TaskMenu.ChosenPage()); break;
		case TASKMENU_RENAME:		this->RenamePin(Entry.sPath, Entry.sLabel); break;
		case TASKMENU_TO_TASKBAR:	this->PinToTaskbar(Entry.sPath); break;
		case TASKMENU_LOCATION:
		{
			uint uId;
			(void)FileOpener::OpenLocation(Entry.sPath, NULL, &uId);
			break;
		}
		case TASKMENU_PROPERTIES:
		{
			PathList Paths;
			Paths.Add(Entry.sPath);
			FilePropertiesForm::Show(NULL, &Paths);
			break;
		}
		case TASKMENU_COMPUTER:		this->StartNamed(EXPLORE); break;
		case TASKMENU_DESKTOP:
			DesktopFiles::Directory(DESKTOP_DIRECTORY, sPath);
			this->OpenPath(sPath);
			break;
		case TASKMENU_TRASH:
			(void)TrashBin::Prepare(); //Until something is deleted it is not there.
			TrashBin::Directory(sPath);
			this->OpenPath(sPath);
			break;
		case TASKMENU_HELP:
			if(FindSystemFile("Documentation", sPath))
			{
				this->OpenPath(sPath);
			}
			break;
		case TASKMENU_PREFERENCES:	this->OpenPreferences(); break;
		case TASKMENU_TASKMANAGER:	this->OpenTaskManager(); break;
		case TASKMENU_RUN:			this->Run.Open(); break;
		case TASKMENU_SHUTDOWN:		Session::ShutDown(); break;
		case TASKMENU_RESTART:		Session::Restart(); break;
		case TASKMENU_EXIT:			Session::Exit(); break;
	}
	this->bOpening = bBefore;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::OpenPreferences(int iPage)
{
	uint uId = 0;
	const uint uResult = DesktopSettings::OpenPreferences(iPage, &uId);
	if(uResult != PROCESS_EXITED)
	{
		char sError[128];
		snprintf(sError, sizeof(sError), "Preferences could not be started: it %s.", StartErrorText(uResult));
		MessageBox::Show(this, sError, "Desktop", MB_OK, ICON_ERROR);
		return;
	}
	this->Started(uId);
}

void Taskbar::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	const bool bBefore = this->bOpening;
	this->bOpening = true; //The item that was chosen has to stay until this is done.
	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	this->bOpening = bBefore;
}

void Taskbar::OnFormButton(Component *pSender)
{
	const TaskButton *pButton = static_cast<TaskButton *>(pSender);
	if(pButton->uState == FORMSTATE_MINIMIZED)
	{
		Desktop::SetState(pButton->uForm, FORMSTATE_NORMAL); //Displayed again, and active.
	}
	else if(pButton->bActive)
	{
		Desktop::SetState(pButton->uForm, FORMSTATE_MINIMIZED);
	}
	else{
		Desktop::Activate(pButton->uForm);
	}
}

void Taskbar::OnTick(Component *pSender)
{
	this->UpdateClock();
	this->Status.Volume.Check();
	this->UpdateStatus();
	if(this->NetworkPopup.IsOpen())
	{
		this->NetworkPopup.Update();
	}
	this->CheckShortcuts();

	//Processes that ended are forgotten, which also frees what the kernel keeps of them.
	bool bEnded = false;
	for(uint uIndex = 0; uIndex < this->uProcessCount; )
	{
		int iExitCode;
		if(WaitProcess(this->uProcesses[uIndex], 0, &iExitCode) != PROCESS_RUNNING)
		{
			this->uProcesses[uIndex] = this->uProcesses[--this->uProcessCount];
			bEnded = true;
		}
		else{
			uIndex++;
		}
	}
	if(bEnded)
	{
		this->Refresh();
	}
}

void Taskbar::UpdateClock(void)
{
	SystemTime Time;
	GetTime(&Time);
	if(Application::RefreshPrefs())
	{
		Desktop::PreferencesChanged(); //Someone changed the files, like with Notepad: the other applications do not look at them.
	}
	char sClock[PREFERENCES_TEXT_SIZE];
	Application::Prefs()->FormatTime(&Time, false, sClock, sizeof(sClock));
	this->Clock.SetText(sClock);

	const int iNeeded = Painter::TextWidth(sClock) + 2 * CLOCK_MARGIN;
	const int iWidth = (iNeeded > CLOCK_WIDTH) ? iNeeded : CLOCK_WIDTH;
	if(iWidth != this->iClockWidth)
	{
		this->iClockWidth = iWidth;
		this->PlaceRight();
		this->Refresh(); //The buttons of the forms have more room now, or less.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

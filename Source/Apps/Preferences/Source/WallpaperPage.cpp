////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PREFERENCES_WALLPAPERPAGE_CPP_
#define _PREFERENCES_WALLPAPERPAGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The tab Wallpaper, see PreferencesPages.h. What it chooses is in Settings.yaml of the desktop, see Common/FileTools/Wallpaper.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "PreferencesPages.h"
#include "Common/Forms/FileDialog.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONTROL_X		90
#define PREVIEW_Y		140
#define PREVIEW_HEIGHT	144		//The width follows from the shape of the screen.

static const char * const gOpacities[][2] = { { "100%", "100" }, { "75%", "75" }, { "50%", "50" }, { "35%", "35" }, { "25%", "25" },
	{ "15%", "15" }, { "10%", "10" } };

////////////////////////////////////////////////////////////////////////////////////////////////////////

WallpaperPreview::WallpaperPreview(void)
{
	this->sLoaded[0] = '\0';
	this->uColor = COLOR_DESKTOP;
}

void WallpaperPreview::SetWallpaper(const WALLPAPER *pWallpaper, uint uColor)
{
	if(strcmp(this->sLoaded, pWallpaper->sPath) != 0)
	{
		snprintf(this->sLoaded, sizeof(this->sLoaded), "%s", pWallpaper->sPath);
		this->Picture.Clear();
		if(this->sLoaded[0])
		{
			(void)this->Picture.Load(this->sLoaded);
		}
	}
	this->uColor = uColor;
	const Rect rScreen = Application::WorkArea();
	(void)Wallpaper::Render(&this->Screen, this->iWidth, this->iHeight, &this->Picture, pWallpaper->uMode, pWallpaper->uOpacity, uColor,
		rScreen.iWidth);
	this->Invalidate();
}

void WallpaperPreview::OnPaint(Painter *pPainter)
{
	if(this->Screen.IsEmpty())
	{
		pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->uColor);
	}
	else{
		pPainter->DrawPixels(Rect(0, 0, this->Screen.Width(), this->Screen.Height()), this->Screen.Pixels(), this->Screen.Width(),
			this->Screen.Height());
	}
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

WallpaperPage::WallpaperPage(void)
{
	memset(&this->Loaded, 0, sizeof(this->Loaded));
	this->AddLabel(&this->PictureLabel, "Picture:", 0, 4);
	this->PathBox.SetBounds(CONTROL_X, 0, 310, 24);
	this->Add(&this->PathBox);
	this->BrowseButton.SetText("Browse...");
	this->BrowseButton.SetBounds(CONTROL_X, 32, 90, 26);
	this->BrowseButton.Click.Add(this, &WallpaperPage::OnBrowse);
	this->Add(&this->BrowseButton);
	this->NoneButton.SetText("None");
	this->NoneButton.SetBounds(CONTROL_X + 98, 32, 90, 26);
	this->NoneButton.Click.Add(this, &WallpaperPage::OnNone);
	this->Add(&this->NoneButton);

	this->AddLabel(&this->ModeLabel, "Position:", 0, 72);
	this->ModeBox.SetBounds(CONTROL_X, 68, 160, 24);
	for(uint uMode = 0; uMode < WALLPAPER_MODES; uMode++)
	{
		this->ModeBox.AddChoice(Wallpaper::ModeName(uMode), Wallpaper::ModeName(uMode));
	}
	this->Add(&this->ModeBox);
	this->AddLabel(&this->OpacityLabel, "Opacity:", 0, 106);
	this->OpacityBox.SetBounds(CONTROL_X, 102, 80, 24);
	for(uint uOpacity = 0; uOpacity < sizeof(gOpacities) / sizeof(gOpacities[0]); uOpacity++)
	{
		this->OpacityBox.AddChoice(gOpacities[uOpacity][0], gOpacities[uOpacity][1]);
	}
	this->Add(&this->OpacityBox);

	this->Preview.SetBounds(CONTROL_X, PREVIEW_Y, PREVIEW_HEIGHT * 4 / 3, PREVIEW_HEIGHT);
	this->Add(&this->Preview);
	this->AddLabel(&this->Hint, "Transparent parts of a PNG display the color of the desktop.", 0, PREVIEW_Y + PREVIEW_HEIGHT + 8);

	this->PathBox.TextChanged.Add(this, &WallpaperPage::OnChanged);
	this->ModeBox.SelectedIndexChanged.Add(this, &WallpaperPage::OnChanged);
	this->OpacityBox.SelectedIndexChanged.Add(this, &WallpaperPage::OnChanged);
}

void WallpaperPage::Read(WALLPAPER *pOut)
{
	snprintf(pOut->sPath, sizeof(pOut->sPath), "%s", this->PathBox.Text());
	pOut->uMode = (this->ModeBox.SelectedIndex() >= 0) ? (uint)this->ModeBox.SelectedIndex() : WALLPAPER_FILL;
	const int iOpacity = atoi(this->OpacityBox.Value());
	pOut->uOpacity = (iOpacity > 0) ? (uint)iOpacity : 100;
}

void WallpaperPage::Load(Preferences *pPrefs)
{
	Wallpaper::Load(&this->Loaded);
	const WALLPAPER Chosen = this->Loaded;	//Setting the controls raises their events, which change nothing here.
	char sOpacity[12];
	snprintf(sOpacity, sizeof(sOpacity), "%u", Chosen.uOpacity);
	this->ModeBox.Choose(Wallpaper::ModeName(Chosen.uMode));
	this->OpacityBox.Choose(sOpacity);
	this->PathBox.SetText(Chosen.sPath);
	//The shape of the screen.
	const Rect rScreen = Application::WorkArea();
	if(rScreen.iWidth > 0 && rScreen.iHeight > 0)
	{
		const int iWidth = PREVIEW_HEIGHT * rScreen.iWidth / rScreen.iHeight;
		this->Preview.SetBounds(CONTROL_X, PREVIEW_Y, (iWidth < 416 - CONTROL_X) ? iWidth : 416 - CONTROL_X, PREVIEW_HEIGHT);
	}
	this->OnChanged(NULL);
}

void WallpaperPage::OnChanged(Component *pSender)
{
	WALLPAPER Now;
	this->Read(&Now);
	this->Preview.SetWallpaper(&Now, DesktopSettings::Color());
}

void WallpaperPage::OnBrowse(Component *pSender)
{
	OpenFileDialog Dialog;
	Dialog.SetExtensions(".png;.jpg;.jpeg;.bmp");
	if(Dialog.ShowDialog(this->FindForm()) == DIALOG_OK)
	{
		this->PathBox.SetText(Dialog.FileName());
	}
}

void WallpaperPage::OnNone(Component *pSender)
{
	this->PathBox.SetText("");
}

const char *WallpaperPage::Check(void)
{
	return (!this->PathBox.Text()[0] || this->Preview.IsReadable()) ? NULL : "The picture can not be read. It has to be a PNG, JPEG or BMP file.";
}

//Only when something was changed here, so that a change in the file stays.
bool WallpaperPage::StoreDesktop(void)
{
	WALLPAPER Now;
	this->Read(&Now);
	if(strcmp(Now.sPath, this->Loaded.sPath) == 0 && Now.uMode == this->Loaded.uMode && Now.uOpacity == this->Loaded.uOpacity)
	{
		return true;
	}
	if(!Wallpaper::Save(&Now))
	{
		return false;
	}
	this->Loaded = Now;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

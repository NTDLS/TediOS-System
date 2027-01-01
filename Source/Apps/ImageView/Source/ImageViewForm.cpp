////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGEVIEW_IMAGEVIEWFORM_CPP_
#define _IMAGEVIEW_IMAGEVIEWFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ImageViewForm, see ImageViewForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Application/API.h"

#include "ImageViewForm.h"
#include "Resources.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define READ_AT_ONCE	32		//Files of the directory.

static const char *sKeysText =
	"The left and right arrow display the other pictures of the directory.\n"
	"\n"
	"+ and - zoom, and so does the wheel. 1 displays the actual size, F all of the picture. Drag the picture with the mouse to move "
	"it around.\n"
	"\n"
	"Ctrl+O opens a picture, Ctrl+E edits it in Paint.";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PictureView::PictureView(void)
{
	this->sMessage[0] = '\0';
	this->SetPanning(true);
}

void PictureView::SetMessage(const char *sText)
{
	snprintf(this->sMessage, sizeof(this->sMessage), "%s", sText);
	this->Invalidate();
}

void PictureView::OnPaint(Painter *pPainter)
{
	ImageBox::OnPaint(pPainter);
	if(this->sMessage[0])
	{
		pPainter->DrawTextAligned(Rect(0, 0, this->iWidth, this->iHeight), this->sMessage, COLOR_TEXT, TEXTALIGN_CENTER);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ImageViewForm::ImageViewForm(void)
{
	this->sPath[0] = '\0';
	memset(&this->Loaded, 0, sizeof(this->Loaded));
	this->View.SetImage(&this->Shown);
	this->View.SetFit();
	this->View.SetMessage("Ctrl+O opens a picture.");
	this->View.ZoomChanged.Add(this, &ImageViewForm::OnZoomChanged);
	this->View.Focus();
	this->FilesDropped.Add(this, &ImageViewForm::OnFilesDropped);
}

void ImageViewForm::Start(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(sPath[0] && FullPath(sPath, sFull))
	{
		this->Load(sFull);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *NameOf(const char *sPath)
{
	return sPath + LastIndexOf(sPath, '\\') + 1;
}

static bool IsPictureName(const char *sName)
{
	const int iDot = LastIndexOf(sName, '.');
	return iDot >= 0 && (strcmpi(sName + iDot, ".png") == 0 || strcmpi(sName + iDot, ".bmp") == 0
		|| strcmpi(sName + iDot, ".jpg") == 0 || strcmpi(sName + iDot, ".jpeg") == 0);
}

//A picture that can not be displayed is still the current one: the arrows go on from there.
void ImageViewForm::Load(const char *sPath)
{
	if(sPath != this->sPath)
	{
		strcpy(this->sPath, sPath);
	}
	memset(&this->Loaded, 0, sizeof(this->Loaded));
	FileSystem::GetFileInfo(sPath, &this->Loaded);

	char sText[APPLICATION_MAX_PATH + 64];
	if(this->Shown.Load(sPath))
	{
		this->View.SetMessage("");
	}
	else{
		snprintf(sText, sizeof(sText), "%s: %s", NameOf(sPath), this->Shown.ErrorText());
		this->View.SetMessage(sText);
	}
	snprintf(sText, sizeof(sText), "%s - ImageView", NameOf(sPath));
	this->SetText(sText);
	this->View.SetFit();
	this->UpdateStatus();
}

void ImageViewForm::UpdateStatus(void)
{
	char sText[48];
	sText[0] = '\0';
	if(!this->Shown.IsEmpty())
	{
		snprintf(sText, sizeof(sText), "%d x %d", this->Shown.Width(), this->Shown.Height());
	}
	this->Status.SetPanelText(this->SizePanel, sText);
	this->Status.SetText(this->sPath);

	//Which one of the directory it is.
	uint uCount = 0;
	uint uBefore = 0;
	char sDirectory[APPLICATION_MAX_PATH];
	strcpy(sDirectory, this->sPath);
	const int iSlash = LastIndexOf(sDirectory, '\\');
	SYSFILEINFO *pFiles = (iSlash >= 0) ? (SYSFILEINFO *)malloc(READ_AT_ONCE * sizeof(SYSFILEINFO)) : NULL;
	if(pFiles)
	{
		sDirectory[(iSlash == 2) ? 3 : iSlash] = '\0'; //"C:\" keeps its "\".
		uint uPosition = 0;
		uint uRead;
		while((uRead = FileSystem::ReadDirectory(sDirectory, &uPosition, pFiles, READ_AT_ONCE)) != 0 && uRead != FILE_ERROR)
		{
			for(uint uFile = 0; uFile < uRead; uFile++)
			{
				if(!(pFiles[uFile].uAttributes & FILEATTRIB_DIRECTORY) && IsPictureName(pFiles[uFile].sName))
				{
					uCount++;
					uBefore += strcmpi(pFiles[uFile].sName, NameOf(this->sPath)) < 0 ? 1 : 0;
				}
			}
		}
		free(pFiles);
	}
	sText[0] = '\0';
	if(uCount > 0 && uBefore < uCount)
	{
		snprintf(sText, sizeof(sText), "%u of %u", uBefore + 1, uCount);
	}
	this->Status.SetPanelText(this->PlacePanel, sText);
	this->OnZoomChanged(this);
}

void ImageViewForm::ShowOther(int iStep)
{
	char sNew[APPLICATION_MAX_PATH];
	if(this->sPath[0] && FileSystem::OtherFile(this->sPath, IsPictureName, iStep, sNew))
	{
		this->Load(sNew);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//File:

void ImageViewForm::OnFileOpening(Component *pSender)
{
	this->EditItem->SetEnabled(this->sPath[0] != '\0');
	this->PreviousItem->SetEnabled(this->sPath[0] != '\0');
	this->NextItem->SetEnabled(this->sPath[0] != '\0');
}

//Files that were dropped on the form: the first one is opened.
void ImageViewForm::OnFilesDropped(Component *pSender)
{
	char sPath[APPLICATION_MAX_PATH];
	strncpy(sPath, this->DragFiles()[0], APPLICATION_MAX_PATH - 1);
	sPath[APPLICATION_MAX_PATH - 1] = 0;
	this->Load(sPath);
}

void ImageViewForm::OnOpen(Component *pSender)
{
	OpenFileDialog Dialog;
	Dialog.SetExtensions(".png;.jpg;.jpeg;.bmp;*");
	if(this->sPath[0])
	{
		char sDirectory[APPLICATION_MAX_PATH];
		strcpy(sDirectory, this->sPath);
		sDirectory[LastIndexOf(sDirectory, '\\') + 1] = '\0';
		Dialog.SetDirectory(sDirectory);
	}
	if(Dialog.ShowDialog(this) == DIALOG_OK)
	{
		this->Load(Dialog.FileName());
	}
}

void ImageViewForm::OnPrevious(Component *pSender)
{
	this->ShowOther(-1);
}

void ImageViewForm::OnNext(Component *pSender)
{
	this->ShowOther(1);
}

void ImageViewForm::OnEdit(Component *pSender)
{
	char sApplication[APPLICATION_MAX_PATH];
	char sArguments[PATH_ARGUMENT_SIZE] = "";
	uint uId;
	(void)AddArgument(sArguments, sizeof(sArguments), this->sPath);
	if(!FindInstalledApplication("PAINT", sApplication) || StartApplication(sApplication, sArguments, &uId) != PROCESS_EXITED)
	{
		MessageBox::Show(this, "Paint could not be started.", "Edit in Paint", MB_OK, ICON_ERROR);
	}
}

void ImageViewForm::OnExit(Component *pSender)
{
	this->Close();
}

//Back from another application, like Paint: the picture is read again if the file changed.
void ImageViewForm::OnActivated(Component *pSender)
{
	SYSFILEINFO Info;
	if(this->sPath[0] && FileSystem::GetFileInfo(this->sPath, &Info)
		&& (Info.uSize != this->Loaded.uSize || memcmp(&Info.Modified, &this->Loaded.Modified, sizeof(Info.Modified)) != 0))
	{
		this->Load(this->sPath);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//View and Help:

void ImageViewForm::OnViewOpening(Component *pSender)
{
	this->ActualItem->SetChecked(!this->View.IsFit() && this->View.Percent() == 100);
	this->FitItem->SetChecked(this->View.IsFit());
}

void ImageViewForm::OnZoomIn(Component *pSender)
{
	this->View.ZoomIn();
}

void ImageViewForm::OnZoomOut(Component *pSender)
{
	this->View.ZoomOut();
}

void ImageViewForm::OnActual(Component *pSender)
{
	this->View.SetZoom(IMAGEBOX_ACTUAL);
}

void ImageViewForm::OnFit(Component *pSender)
{
	this->View.SetFit();
}

void ImageViewForm::OnZoomChanged(Component *pSender)
{
	char sText[16];
	sText[0] = '\0';
	if(!this->Shown.IsEmpty())
	{
		snprintf(sText, sizeof(sText), "%d%%", this->View.Percent());
	}
	this->Status.SetPanelText(this->ZoomPanel, sText);
}

void ImageViewForm::OnKeys(Component *pSender)
{
	MessageBox::Show(this, sKeysText, "Keys", MB_OK, ICON_INFORMATION);
}

void ImageViewForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETYPES_FILETYPEFORM_CPP_
#define _FILETYPES_FILETYPEFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of FileTypeForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Imaging/ApplicationIcon.h"

#include "FileTypeForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ICONS_DIRECTORY	"System\\Icons\\FileTypes"

////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileTypeForm::ShownName(const char *sApplication, char *sOut)
{
	snprintf(sOut, FILE_MAX_NAME, "%s", sApplication + LastIndexOf(sApplication, '\\') + 1);
	const int iDot = LastIndexOf(sOut, '.');
	if(iDot > 0 && strcmpi(sOut + iDot, APPLICATION_EXTENSION) == 0)
	{
		sOut[iDot] = '\0';
	}
}

FileTypeForm::FileTypeForm(AssociationsFile *pTypes, const char *sExtension)
{
	this->pTypes = pTypes;
	CopyText(this->sOld, sizeof(this->sOld), sExtension ? sExtension : "");

	char sTitle[ASSOCIATIONS_EXTENSION_SIZE + 16];
	snprintf(sTitle, sizeof(sTitle), "Edit .%s", this->sOld);
	this->SetText(sExtension ? sTitle : "Add a file type");
	if(sExtension)
	{
		pTypes->Get(sExtension, &this->Type);
	}
	this->SmallPicture.SetSizeMode(PICTURE_CENTER);
	this->LargePicture.SetSizeMode(PICTURE_CENTER);
	this->ExtensionBox.SetText(this->sOld);
	this->NameBox.SetMaxLength(ASSOCIATIONS_NAME_SIZE - 1);
	this->NameBox.SetText(this->Type.sName);
	this->SmallBox.SetMaxLength(APPLICATION_MAX_PATH - 1);
	this->SmallBox.SetText(this->Type.sSmall);
	this->LargeBox.SetMaxLength(APPLICATION_MAX_PATH - 1);
	this->LargeBox.SetText(this->Type.sLarge);
	this->ListApps(0);
	this->OnIconChanged(this);
	this->ExtensionBox.Focus();
}

bool FileTypeForm::Warn(const char *sText, Control *pFocus)
{
	MessageBox::Show(this, sText, this->Text(), MB_OK, ICON_WARNING);
	pFocus->Focus();
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//The applications:

void FileTypeForm::ListApps(int iSelect)
{
	this->Apps.Clear();
	for(uint uApp = 0; uApp < this->Type.Applications.Count(); uApp++)
	{
		const char *sApplication = this->Type.Applications.Get(uApp);
		char sPath[APPLICATION_MAX_PATH];
		char sName[FILE_MAX_NAME];
		char sText[FILE_MAX_NAME + 24];
		const bool bThere = FindInstalledApplication(sApplication, sPath);
		ShownName(sApplication, sName);
		snprintf(sText, sizeof(sText), bThere ? "%s" : "%s (not installed)", sName);
		const int iItem = this->Apps.Add(sText, NULL, ICON_APPLICATION);
		if(iItem >= 0 && bThere)
		{
			this->Apps.SetItemImage(iItem, ApplicationIcon::Get(sPath, ICON_SIZE));
		}
	}
	const int iCount = this->Apps.Count();
	iSelect = (iSelect < iCount) ? iSelect : iCount - 1;
	this->Apps.SetSelectedIndex(iSelect);
	if(iSelect >= 0)
	{
		this->Apps.EnsureVisible(iSelect);
	}
	this->UpdateButtons();
}

void FileTypeForm::UpdateButtons(void)
{
	const int iApp = this->Apps.SelectedIndex();
	this->RemoveApp.SetEnabled(iApp >= 0);
	this->UpButton.SetEnabled(iApp > 0);
	this->DownButton.SetEnabled(iApp >= 0 && iApp < this->Apps.Count() - 1);
}

void FileTypeForm::OnAppSelected(Component *pSender)
{
	this->UpdateButtons();
}

void FileTypeForm::OnAddApp(Component *pSender)
{
	OpenFileDialog *pDialog = new OpenFileDialog();
	pDialog->SetText("Add an app");
	char sDirectory[APPLICATION_MAX_PATH];
	if(FindSystemFile(APPS_DIRECTORY, sDirectory))
	{
		pDialog->SetDirectory(sDirectory);
	}
	pDialog->SetExtensions(APPLICATION_EXTENSION);
	if(pDialog->ShowDialog(this) == DIALOG_OK)
	{
		const char *sPath = pDialog->FileName();
		if(strcmpi(FileAssociations::ExtensionOf(sPath), APPLICATION_EXTENSION + 1) != 0)
		{
			MessageBox::Show(this, "Apps are " APPLICATION_EXTENSION " files.", this->Text(), MB_OK, ICON_WARNING);
		}
		else{
			//One that comes with TightOS goes by its name alone, which also works when TightOS is on another disk.
			char sName[FILE_MAX_NAME], sSystem[APPLICATION_MAX_PATH];
			ShownName(sPath, sName);
			const char *sApplication = (FindSystemApplication(sName, sSystem) && strcmpi(sSystem, sPath) == 0) ? sName : sPath;
			uint uApp = 0;
			while(uApp < this->Type.Applications.Count()
				&& !FileAssociations::SameApplication(this->Type.Applications.Get(uApp), sApplication))
			{
				uApp++;
			}
			if(uApp < this->Type.Applications.Count() || this->Type.Applications.Add(sApplication))
			{
				this->ListApps((int)uApp);
			}
		}
	}
	delete pDialog;
	this->Apps.Focus();
}

void FileTypeForm::OnRemoveApp(Component *pSender)
{
	const int iApp = this->Apps.SelectedIndex();
	if(iApp >= 0)
	{
		this->Type.Applications.Remove(iApp);
		this->ListApps(iApp);
		this->Apps.Focus();
	}
}

void FileTypeForm::OnUp(Component *pSender)
{
	const int iApp = this->Apps.SelectedIndex();
	if(iApp > 0)
	{
		this->Type.Applications.Swap(iApp, iApp - 1);
		this->ListApps(iApp - 1);
	}
}

void FileTypeForm::OnDown(Component *pSender)
{
	const int iApp = this->Apps.SelectedIndex();
	if(iApp >= 0 && iApp < this->Apps.Count() - 1)
	{
		this->Type.Applications.Swap(iApp, iApp + 1);
		this->ListApps(iApp + 1);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//The icons:

void FileTypeForm::FullPath(const char *sPath, char *sOut)
{
	const char *sFile = this->pTypes->Path();
	if(sPath[0] == '\\')
	{
		snprintf(sOut, APPLICATION_MAX_PATH, "%c:%s", sFile[0], sPath);
	}
	else if(sPath[0] && sPath[1] == ':')
	{
		CopyText(sOut, APPLICATION_MAX_PATH, sPath);
	}
	else{
		snprintf(sOut, APPLICATION_MAX_PATH, "%.*s%s", LastIndexOf(sFile, '\\') + 1, sFile, sPath);	//Next to the file.
	}
}

void FileTypeForm::ShowPicture(Picture *pPicture, TextBox *pBox, Image *pImage)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	this->FullPath(pBox->Text(), sPath);
	const bool bLoaded = pBox->Text()[0] && FileSystem::GetFileInfo(sPath, &Info)
		&& !(Info.uAttributes & FILEATTRIB_DIRECTORY) && pImage->Load(sPath);
	pPicture->SetImage(bLoaded ? pImage : NULL);
	pPicture->Invalidate();
}

void FileTypeForm::OnIconChanged(Component *pSender)
{
	this->ShowPicture(&this->SmallPicture, &this->SmallBox, &this->SmallImage);
	this->ShowPicture(&this->LargePicture, &this->LargeBox, &this->LargeImage);
}

//The path of a picture that the user chooses. One on the disk of the file is written without the drive.
bool FileTypeForm::Browse(TextBox *pBox)
{
	OpenFileDialog *pDialog = new OpenFileDialog();
	pDialog->SetText("Choose an icon");
	char sDirectory[APPLICATION_MAX_PATH];
	if(pBox->Text()[0])
	{
		this->FullPath(pBox->Text(), sDirectory);
		sDirectory[LastIndexOf(sDirectory, '\\')] = '\0';
		pDialog->SetDirectory(sDirectory);
	}
	else if(FindSystemFile(ICONS_DIRECTORY, sDirectory))
	{
		pDialog->SetDirectory(sDirectory);
	}
	pDialog->SetExtensions(".png");
	const bool bChosen = pDialog->ShowDialog(this) == DIALOG_OK;
	if(bChosen)
	{
		const char *sPath = pDialog->FileName();
		const char cDisk = this->pTypes->Path()[0];
		pBox->SetText((sPath[0] && sPath[1] == ':' && (sPath[0] | 0x20) == (cDisk | 0x20)) ? sPath + 2 : sPath);
		this->OnIconChanged(this);
	}
	delete pDialog;
	return bChosen;
}

void FileTypeForm::OnBrowseSmall(Component *pSender)
{
	//The icons of TightOS come in pairs, "Text_16.png" and "Text_32.png".
	if(!this->Browse(&this->SmallBox) || this->LargeBox.Text()[0])
	{
		return;
	}
	char sLarge[APPLICATION_MAX_PATH], sPath[APPLICATION_MAX_PATH];
	CopyText(sLarge, sizeof(sLarge), this->SmallBox.Text());
	const int iLength = (int)strlen(sLarge);
	if(iLength > 7 && strcmpi(sLarge + iLength - 7, "_16.png") == 0)
	{
		sLarge[iLength - 6] = '3';
		sLarge[iLength - 5] = '2';
		this->FullPath(sLarge, sPath);
		SYSFILEINFO Info;
		if(FileSystem::GetFileInfo(sPath, &Info))
		{
			this->LargeBox.SetText(sLarge);
			this->OnIconChanged(this);
		}
	}
}

void FileTypeForm::OnBrowseLarge(Component *pSender)
{
	this->Browse(&this->LargeBox);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//OK:

//Extensions separated by commas or spaces, with or without their dots.
bool FileTypeForm::ReadExtensions(void)
{
	this->Typed.Clear();
	const char *pAt = this->ExtensionBox.Text();
	while(*pAt)
	{
		while(*pAt == ' ' || *pAt == ',' || *pAt == ';' || *pAt == '.')
		{
			pAt++;
		}
		char sExtension[ASSOCIATIONS_EXTENSION_SIZE];
		uint uLength = 0;
		for(; *pAt && *pAt != ' ' && *pAt != ',' && *pAt != ';'; pAt++)
		{
			const char c = *pAt;
			if(c == '.' || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
			{
				return this->Warn("An extension is what follows the last dot of a file name, like txt. "
					"It can not have a dot, or \\ / : * ? \" < > |.", &this->ExtensionBox);
			}
			if(uLength == sizeof(sExtension) - 1)
			{
				return this->Warn("That extension is too long.", &this->ExtensionBox);
			}
			sExtension[uLength++] = (c >= 'A' && c <= 'Z') ? c + 'a' - 'A' : c;
		}
		sExtension[uLength] = '\0';
		if(!uLength)
		{
			continue;
		}
		if(strcmpi(sExtension, APPLICATION_EXTENSION + 1) == 0 && this->Apps.Count())
		{
			return this->Warn("Applications start by themselves: nothing else can open " APPLICATION_EXTENSION " files.",
				&this->ExtensionBox);
		}
		if(this->Typed.Find(sExtension) < 0 && !this->Typed.Add(sExtension))
		{
			return this->Warn("There is not enough memory.", &this->ExtensionBox);
		}
	}
	return this->Typed.Count() || this->Warn("Type an extension, like txt.", &this->ExtensionBox);
}

bool FileTypeForm::ReadIcons(void)
{
	TextBox *pBoxes[2] = { &this->SmallBox, &this->LargeBox };
	for(uint uBox = 0; uBox < 2; uBox++)
	{
		if(pBoxes[uBox]->Text()[0])
		{
			char sPath[APPLICATION_MAX_PATH];
			Image Loaded;
			this->FullPath(pBoxes[uBox]->Text(), sPath);
			if(!Loaded.Load(sPath))
			{
				char sText[APPLICATION_MAX_PATH + 96];
				snprintf(sText, sizeof(sText), "%s is not a picture that can be read. Keep it anyway?", sPath);
				if(MessageBox::Show(this, sText, this->Text(), MB_YESNO, ICON_QUESTION) != DIALOG_YES)
				{
					pBoxes[uBox]->Focus();
					return false;
				}
			}
		}
	}
	//One picture alone is written as the small one.
	const bool bSmall = this->SmallBox.Text()[0] != '\0';
	CopyText(this->Type.sSmall, sizeof(this->Type.sSmall), bSmall ? this->SmallBox.Text() : this->LargeBox.Text());
	CopyText(this->Type.sLarge, sizeof(this->Type.sLarge), bSmall ? this->LargeBox.Text() : "");
	return true;
}

void FileTypeForm::OnOk(Component *pSender)
{
	if(!this->ReadExtensions() || !this->ReadIcons())
	{
		return;
	}
	CopyText(this->Type.sName, sizeof(this->Type.sName), this->NameBox.Text());
	Trim(this->Type.sName);
	if(this->Type.IsEmpty())
	{
		this->Warn("Type a name, add an app or choose an icon: there is nothing to keep yet. "
			"To remove a file type, use Delete.", &this->NameBox);
		return;
	}
	for(uint uTyped = 0; uTyped < this->Typed.Count(); uTyped++)
	{
		const char *sExtension = this->Typed.Get(uTyped);
		if(strcmpi(sExtension, this->sOld) != 0 && this->pTypes->Has(sExtension))
		{
			char sText[ASSOCIATIONS_EXTENSION_SIZE + 96];
			snprintf(sText, sizeof(sText), ".%s is in the list already. Replace what it has with this?", sExtension);
			if(MessageBox::Show(this, sText, this->Text(), MB_YESNO, ICON_QUESTION) != DIALOG_YES)
			{
				this->ExtensionBox.Focus();
				return;
			}
		}
	}
	this->SetDialogResult(DIALOG_OK);
}

bool FileTypeForm::Apply(void)
{
	//A changed extension leaves the old one.
	if(this->sOld[0] && this->Typed.Find(this->sOld) < 0)
	{
		this->pTypes->Remove(this->sOld);
	}
	for(uint uTyped = 0; uTyped < this->Typed.Count(); uTyped++)
	{
		if(!this->pTypes->Set(this->Typed.Get(uTyped), &this->Type))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

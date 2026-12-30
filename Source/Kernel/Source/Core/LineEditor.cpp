////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LINEEDITOR_CPP_
#define _LINEEDITOR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Lets the user type and edit a line of text, with the arrow keys, Insert and Delete. Remembers the last lines.
    Ctrl+Z on an empty line is the end of the input, for an application that reads until there is no more.
    Ctrl+V and Shift+Insert type what is in the clipboard. The end of each line in it is like Enter, and what comes after that is typed when the
        application asks for its next line. Ctrl+C throws away what is left.
    Tab is for the application, which can complete what was typed: see LINEINPUT.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "LineEditor.h"
#include "Scheduler.h"
#include "Clipboard.h"

#include "../Drivers/Console.h"
#include "../../../Common/Utf8.H"
#include "../Drivers/Consoles.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/PS2Controller.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

LineEditor *Editor = NULL;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Moves the cursor back, also to the previous row. A '\b' would stop at the start of the row.
static void MoveBack(int iCount)
{
    for(; iCount > 0; iCount--)
    {
        Console->MoveCursorBack();
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Draws the text from the byte iPos to iEnd, and returns how many characters that is.
static int Draw(const char *sText, int iPos, int iEnd)
{
    int iCharacters = 0;
    for(uint uByte = iPos; uByte < (uint)iEnd; iCharacters++)
    {
        Console->PutCh(Utf8Next(sText, &uByte, iEnd));
    }
    return iCharacters;
}

//Draws the text from iPos on, followed by iErase spaces to erase what was there. Returns the cursor to where it was.
static void DrawRest(const char *sText, int iPos, int iLength, int iErase)
{
    const int iCharacters = Draw(sText, iPos, iLength);
    for(int iChar = 0; iChar < iErase; iChar++)
    {
        Console->PutCh(' ');
    }
    MoveBack(iCharacters + iErase);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The text is in the memory of the process, which can change it meanwhile.
static void Remember(char *sOut, const char *sText)
{
    strncpy(sOut, sText, LINE_HISTORY_LENGTH - 1);
    sOut[LINE_HISTORY_LENGTH - 1] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The next key of the paste, if there is one. False at its end.
static bool NextPastedKey(KEYPRESS *pKey)
{
    char sCharacter[UTF8_MAX_BYTES];
    if(!Clipboard::NextPasted(Consoles::Current(), &sCharacter[0]))
    {
        return false;
    }
    uint uBytes = 1;
    const uchar uFirst = (uchar)sCharacter[0];
    const uint uNeeded = (uFirst >= 0xF0) ? 4 : (uFirst >= 0xE0) ? 3 : (uFirst >= 0xC0) ? 2 : 1;
    while(uBytes < uNeeded && Clipboard::NextPasted(Consoles::Current(), &sCharacter[uBytes]))
    {
        uBytes++;
    }
    uint uAt = 0;
    const uint uCharacter = Utf8Next(sCharacter, &uAt, uBytes);

    memset(pKey, 0, sizeof(KEYPRESS));
    pKey->uKey = (uCharacter == '\n') ? KEY_RETURN : 0;
    pKey->uCharacter = (uCharacter == '\n') ? 0 : uCharacter;
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A number from the process, which can be anything.
static int Limit(int iValue, int iMax)
{
    return (iValue < 0) ? 0 : (iValue > iMax) ? iMax : iValue;
}

bool LineEditor::GetText(char *sOutBuf, int iMaxSize, LINEINPUT *pLine)
{
    const int iMaxLength = iMaxSize - 1; //Without the terminating null.
    if(iMaxLength < 0)
    {
        return false;
    }
    const LINEINPUT Line = *pLine;
    const bool bTab = (Line.uFlags & LINEINPUT_TAB) != 0;
    const bool bContinue = (Line.uFlags & LINEINPUT_TABBED) != 0; //After a Tab, with the text of the process.

    KEYPRESS KeyPress;

    bool bInsertMode = false;

    int iPos = 0;
    int iLength = 0;
    int iHistoryPos = this->iHistoryCount; //One past the last line is the new, empty one.

    pLine->uFlags = 0;
    pLine->iLength = 0;
    memset(&KeyPress, 0, sizeof(KEYPRESS));

    Console->ShowCursor();
    if(bContinue)
    {
        iLength = Limit(Line.iLength, iMaxLength);
        sOutBuf[iLength] = '\0';
        iHistoryPos -= Limit(Line.iBack, iHistoryPos);
        iPos = Limit(Line.iPosition, iLength);
        while(iPos > 0 && iPos < iLength && Utf8IsContinuation(sOutBuf[iPos]))
        {
            iPos--;
        }
        (void)Draw(sOutBuf, 0, iPos);
        const int iShown = Limit(Line.iShown, iMaxLength);
        const int iNew = (int)Utf8Length(sOutBuf, iLength);
        DrawRest(sOutBuf, iPos, iLength, (iShown > iNew) ? iShown - iNew : 0);
        if((bInsertMode = (Line.uFlags & LINEINPUT_INSERT) != 0))
        {
            Console->SetCursorSize(12, 14);
        }
    }
    else{
        memset(sOutBuf, 0, iMaxSize);
        KBD->KillCommand(false); //Only a CTRL+C from now on cancels.
    }

    while(true)
    {
        bool bPasted = false;
        while(!(bPasted = !KBD->KillCommand() && NextPastedKey(&KeyPress)) && !KBD->GetLastKey(&KeyPress))
        {
            if(!PS2Controller::WaitForInput(false, true))
            {
                //Like the command prompt of Windows: display that it was cancelled, and leave the line.
                for(; iPos < iLength; iPos++)
                {
                    if(!Utf8IsContinuation(sOutBuf[iPos]))
                    {
                        Console->MoveCursorForward();
                    }
                }
                Console->PutS("^C\n");

                memset(sOutBuf, 0, iMaxSize);
                return false;
            }
        }

        const ushort uKey = KeyPress.uKey;
        if(!bPasted && (((KeyPress.uModifiers & KEYMOD_CTRL) && uKey == KEY_V) || ((KeyPress.uModifiers & KEYMOD_SHIFT) && uKey == KEY_INSERT)))
        {
            Clipboard::Paste(Consoles::Current());
            continue;
        }

        if(!bPasted && (KeyPress.uModifiers & KEYMOD_CTRL) && uKey == KEY_Z)
        {
            if(iLength > 0)
            {
                continue;
            }
            Console->PutS("^Z\n");
            return false; //Without CTRL+C, which is how the application knows the difference.
        }

        if(bTab && !bPasted && uKey == KEY_TAB && !(KeyPress.uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)))
        {
            MoveBack(Utf8Length(sOutBuf, iPos));
            pLine->uFlags = LINEINPUT_TAB | LINEINPUT_TABBED | ((KeyPress.uModifiers & KEYMOD_SHIFT) ? LINEINPUT_BACK : 0) | (bInsertMode ? LINEINPUT_INSERT : 0);
            pLine->iLength = iLength;
            pLine->iPosition = iPos;
            pLine->iShown = Utf8Length(sOutBuf, iLength);
            pLine->iBack = this->iHistoryCount - iHistoryPos;
            return true;
        }

        if(uKey == KEY_ARROWUP || uKey == KEY_ARROWDOWN)
        {
            const int iNewPos = iHistoryPos + (uKey == KEY_ARROWUP ? -1 : 1);
            if(iNewPos < 0 || iNewPos > this->iHistoryCount)
            {
                continue;
            }
            iHistoryPos = iNewPos;

            char sNew[LINE_HISTORY_LENGTH] = "";
            {
                MutexGuard Guard(&this->HistoryLock);
                if(iHistoryPos < this->iHistoryCount)
                {
                    strcpy(sNew, this->sHistory[iHistoryPos]);
                }
            }
            const int iOldLength = Utf8Length(sOutBuf, iLength);

            MoveBack(Utf8Length(sOutBuf, iPos));

            //The buffer of the caller can be smaller than the remembered text.
            for(iLength = 0; iLength < iMaxLength && sNew[iLength]; iLength++)
            {
                sOutBuf[iLength] = sNew[iLength];
            }
            while(iLength > 0 && Utf8IsContinuation(sNew[iLength]))
            {
                iLength--; //Not half of a character.
            }
            sOutBuf[iLength] = '\0';

            Console->PutS(sOutBuf);
            iPos = iLength;
            const int iNew = Utf8Length(sOutBuf, iLength);
            DrawRest(sOutBuf, iPos, iLength, (iOldLength > iNew) ? iOldLength - iNew : 0);
        }
        else if(uKey == KEY_ARROWLEFT)
        {
            if(iPos > 0)
            {
                MoveBack(1);
                iPos = Utf8Before(sOutBuf, iPos);
            }
        }
        else if(uKey == KEY_ARROWRIGHT)
        {
            if(iPos < iLength)
            {
                Console->MoveCursorForward();
                uint uAt = iPos;
                (void)Utf8Next(sOutBuf, &uAt, iLength);
                iPos = uAt;
            }
        }
        else if(uKey == KEY_INSERT)
        {
            if((bInsertMode = !bInsertMode))
            {
                Console->SetCursorSize(12, 14);
            }
            else{
                Console->ShowCursor();
            }
        }
        else if(uKey == KEY_BACKSPACE || uKey == KEY_DELETE)
        {
            if(uKey == KEY_BACKSPACE)
            {
                if(iPos == 0)
                {
                    continue;
                }
                MoveBack(1); //The rest is the same as Delete.
                iPos = Utf8Before(sOutBuf, iPos);
            }

            if(iPos < iLength)
            {
                uint uAt = iPos;
                (void)Utf8Next(sOutBuf, &uAt, iLength);
                const int iBytes = uAt - iPos;
                iLength -= iBytes;
                for(int iChar = iPos; iChar < iLength; iChar++)
                {
                    sOutBuf[iChar] = sOutBuf[iChar + iBytes];
                }
                sOutBuf[iLength] = '\0';
                DrawRest(sOutBuf, iPos, iLength, 1);
            }
        }
        else if(uKey == KEY_RETURN)
        {
            //Whatever is printed next must not end up in the middle of the line.
            for(; iPos < iLength; iPos++)
            {
                if(!Utf8IsContinuation(sOutBuf[iPos]))
                {
                    Console->MoveCursorForward();
                }
            }

            sOutBuf[iLength] = '\0';
            if(iLength > 0 && iLength < (int)sizeof(this->sHistory[0])) //Longer text is not remembered.
            {
                MutexGuard Guard(&this->HistoryLock);
                if(this->iHistoryCount < LINE_HISTORY_SIZE )
                {
                    Remember(this->sHistory[this->iHistoryCount++], sOutBuf);
                }
                else{
                    for(int iCache = 0; iCache < this->iHistoryCount - 1; iCache++)
                    {
                        memset(this->sHistory[iCache], 0, sizeof(this->sHistory[iCache]));
                        strcpy(this->sHistory[iCache], this->sHistory[iCache + 1]);
                    }
                    Remember(this->sHistory[this->iHistoryCount - 1], sOutBuf);
                }
            }
            break;
        }
        else if(KeyPress.uCharacter >= ' ') //Not Tab or Esc, they do not take up exactly one place on the screen.
        {
            char sCharacter[UTF8_MAX_BYTES];
            const int iBytes = Utf8Encode(KeyPress.uCharacter, sCharacter);
            int iReplaced = 0; //Bytes of the character that this one is typed over.
            if(!bInsertMode && !bPasted && iPos < iLength)
            {
                uint uAt = iPos;
                (void)Utf8Next(sOutBuf, &uAt, iLength);
                iReplaced = uAt - iPos;
            }
            if(iLength - iReplaced + iBytes > iMaxLength)
            {
                continue; //The line is full.
            }

            //Make room by moving the rest of the line.
            if(iBytes != iReplaced && iPos + iReplaced < iLength)
            {
                memmove(sOutBuf + iPos + iBytes, sOutBuf + iPos + iReplaced, iLength - iPos - iReplaced);
            }
            iLength += iBytes - iReplaced;
            memcpy(sOutBuf + iPos, sCharacter, iBytes);
            sOutBuf[iLength] = '\0';
            iPos += iBytes;
            Console->PutCh(KeyPress.uCharacter);

            if(!iReplaced && iPos < iLength)
            {
                DrawRest(sOutBuf, iPos, iLength, 0);
            }
        }
    }

    pLine->iLength = iLength;
    return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

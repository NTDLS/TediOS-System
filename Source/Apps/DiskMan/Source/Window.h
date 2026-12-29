////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _Window_H_
#define _Window_H_

#include "Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Window functions.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#define CHAR_SNGL_TOP_RIGHT		0x2510
#define CHAR_SNGL_TOP_LEFT		0x250C
#define CHAR_SNGL_BOT_RIGHT		0x2518
#define CHAR_SNGL_BOT_LEFT		0x2514
#define CHAR_SNGL_HORIZONTAL	0x2500
#define CHAR_SNGL_VERTICAL		0x2502
#define CHAR_SNGL_RIGHT_H_SPLIT	0x251C
#define CHAR_SNGL_LEFT_H_SPLIT	0x2524

#define CHAR_DBL_TOP_RIGHT		0x2557
#define CHAR_DBL_TOP_LEFT		0x2554
#define CHAR_DBL_BOT_RIGHT		0x255D
#define CHAR_DBL_BOT_LEFT		0x255A
#define CHAR_DBL_HORIZONTAL		0x2550
#define CHAR_DBL_VERTICAL		0x2551
#define CHAR_DBL_RIGHT_H_SPLIT	0x2563
#define CHAR_DBL_LEFT_H_SPLIT	0x2560

#define CHAR_PROGRESS_BLOCK		0x2592


void MessageBox(const char *sText);

void DrawDoubleBox(ushort uX, ushort uY, ushort uWidth, ushort uHeight);
void DrawSingleBox(ushort uX, ushort uY, ushort uWidth, ushort uHeight);
void DrawDoubleVLineAt(ushort uX, ushort uY, ushort uLength);
void DrawSingleVLineAt(ushort uX, ushort uY, ushort uLength);
void DrawSingleHLineAt(ushort uX, ushort uY, ushort uLength);
void DrawDoubleHLineAt(ushort uX, ushort uY, ushort uLength);

void DrawWindow(const char *sTitle, ushort uLeft, ushort uTop, ushort uWidth, ushort uBodyHeight);
void DrawWindow(const char *sTitle, ushort uLeft, ushort uTop, ushort uWidth, ushort uBodyHeight, unsigned char cFill);

void DrawParentWindow(const char *sText);
void DrawParentWindow(ushort uX, ushort uY,
				ushort uWidth, ushort uHeight, const char *sText);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

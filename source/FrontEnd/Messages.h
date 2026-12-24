#pragma once

#include "../Core/_types.h"

// the strings are char *, not GxtChar *, and messages have no labels
class CQueuedMessage
{
public:
    char* pMessage;
    uint16 Colour;
    uint32 Duration;
    uint32 WhenStarted;
    int32 NumberToInsert;
    int32 NumberToInsert2;
    int32 NumberToInsert3;
    int32 NumberToInsert4;
    int32 NumberToInsert5;
    int32 NumberToInsert6;
    char* pShortMessage;
};

// the rows CHud draws big messages in
enum
{
    BIG_MESSAGE_COMPLETE,
    BIG_MESSAGE_TITLE,
    BIG_MESSAGE_WASTED,
    BIG_MESSAGE_4,
    BIG_MESSAGE_5,
    BIG_MESSAGE_6,
    BIG_MESSAGE_7,
    NUM_BIG_MESSAGE_ROWS,
};

// the longest message CMessages builds (InsertNumberInString's and InsertStringInString's results, Display's string)
#define MAX_GXT_MESSAGE_LENGTH 400

// the most lines CutString cuts a string into
#define MAX_CUT_STRINGS 8

class CMessages
{
public:
    enum
    {
        MAX_NUM_BRIEF_MESSAGES = 8
    };
    enum
    {
        MAX_NUM_BIG_MESSAGES = 4
    };
    static CQueuedMessage BIGMessages[NUM_BIG_MESSAGE_ROWS][MAX_NUM_BIG_MESSAGES];
    static CQueuedMessage BriefMessages[MAX_NUM_BRIEF_MESSAGES];

    static void Init();
    static uint16 GetGxtStringLength(char* pGxtString);
    static void GxtStringCopy(char* pDest, char* pSource, uint16 MaxLength);
    static bool GxtStringCompare(char* pGxtString1, char* pGxtString2, uint16 NumOfCharsToCompare);
    static void Process();
    static void Display(bool bBeforeFade);
    static void AddMessage(char* pText, uint32 Duration, uint16 Colour);
    static void AddMessageJumpQ(char* pText, uint32 Duration, uint16 Colour);
    static void ClearMessages(bool bIgnoreMissionTitle);
    static void ClearSmallMessagesOnly();
    static void AddBigMessage(char* pText, uint32 Duration, uint16 Row);
    static void AddBigMessageQ(char* pText, uint32 Duration, uint16 Row);
    static void InsertNumberInString(char* pOriginalString, int32 NumberToInsert, int32 NumberToInsert2, int32 NumberToInsert3, int32 NumberToInsert4, int32 NumberToInsert5,
                                     int32 NumberToInsert6, char* pNewString);
    static void InsertStringInString(char* pBigString, char* pSmallString);
    static void InsertPlayerControlKeysInString(char* pString);
    static void AddMessageWithNumber(char* pText, uint32 Duration, uint16 Colour, int32 NumToInsert, int32 NumToInsert2, int32 NumToInsert3, int32 NumToInsert4, int32 NumToInsert5,
                                     int32 NumToInsert6);
    static void AddMessageJumpQWithNumber(char* pText, uint32 Duration, uint16 Colour, int32 NumToInsert, int32 NumToInsert2, int32 NumToInsert3, int32 NumToInsert4,
                                          int32 NumToInsert5, int32 NumToInsert6);
    static void AddBigMessageWithNumber(char* pText, uint32 Duration, uint16 Row, int32 NumToInsert, int32 NumToInsert2, int32 NumToInsert3, int32 NumToInsert4, int32 NumToInsert5,
                                        int32 NumToInsert6);
    static void AddMessageJumpQWithString(char* pText, uint32 Duration, uint16 Colour, char* pShortText);
    static void ClearThisPrint(char* pText);
    static void ClearThisBigPrint(char* pText);
    static void ClearThisBigPrintNow(uint32 Row);
    static void ClearAllMessagesDisplayedByGame(bool bIgnoreMissionTitle);
};

// sa-mp's CGame::DisplayGameText: clears the messages, then shows the text in style row 0-6
void DisplayGameText(const char* szText, int iTime, int iStyle);

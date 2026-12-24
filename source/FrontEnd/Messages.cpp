#include "Messages.h"

#include "../Core/Timer.h"
#include "../Peds/Input/ControllerConfig.h"
#include "../Renderer/Font.h"
#include "../Renderer/RenderZone.h"
#include "../Scripts/Script.h"
#include "Hud.h"

#include <tracy/Tracy.hpp>

#include <stddef.h>
#include <stdio.h>
#include <string.h>

extern float BigMessageInUse[NUM_BIG_MESSAGE_ROWS];

CQueuedMessage CMessages::BIGMessages[NUM_BIG_MESSAGE_ROWS][MAX_NUM_BIG_MESSAGES];
CQueuedMessage CMessages::BriefMessages[MAX_NUM_BRIEF_MESSAGES];

static void SetMessage(CQueuedMessage& Message, char* pText, uint32 Duration, uint16 Colour, int32 Number = -1, int32 Number2 = -1, int32 Number3 = -1, int32 Number4 = -1,
                       int32 Number5 = -1, int32 Number6 = -1, char* pShortText = NULL)
{
    Message.pMessage = pText;
    Message.Colour = Colour;
    Message.Duration = Duration;
    Message.WhenStarted = CTimer::GetTimeInMilliseconds();
    Message.NumberToInsert = Number;
    Message.NumberToInsert2 = Number2;
    Message.NumberToInsert3 = Number3;
    Message.NumberToInsert4 = Number4;
    Message.NumberToInsert5 = Number5;
    Message.NumberToInsert6 = Number6;
    Message.pShortMessage = pShortText;
}

// NULL when the queue is full
static CQueuedMessage* FindFreeMessage(CQueuedMessage* pQueue, int32 Size)
{
    for (int32 i = 0; i < Size; i++)
    {
        if (!pQueue[i].pMessage)
            return &pQueue[i];
    }
    return NULL;
}

static void RemoveMessage(CQueuedMessage* pQueue, int32 Size, int32 Index)
{
    int32 i = Index;
    for (; i < Size - 1 && pQueue[i + 1].pMessage; i++)
        pQueue[i] = pQueue[i + 1];
    pQueue[i].pMessage = NULL;

    // the next one's time starts when it gets on the screen
    if (Index == 0)
        pQueue[0].WhenStarted = CTimer::GetTimeInMilliseconds();
}

static void RemoveExpiredMessage(CQueuedMessage* pQueue, int32 Size)
{
    if (pQueue[0].pMessage && CTimer::GetTimeInMilliseconds() > pQueue[0].WhenStarted + pQueue[0].Duration)
        RemoveMessage(pQueue, Size, 0);
}

static void RemoveMessagesWithText(CQueuedMessage* pQueue, int32 Size, const char* pText)
{
    int32 i = 0;
    while (i < Size && pQueue[i].pMessage)
    {
        if (strcmp(pQueue[i].pMessage, pText) == 0)
            RemoveMessage(pQueue, Size, i);
        else
            i++;
    }
}

void CMessages::Init()
{
    int16 C, Counter2;

    for (C = 0; C < NUM_BIG_MESSAGE_ROWS; C++)
    {
        for (Counter2 = 0; Counter2 < MAX_NUM_BIG_MESSAGES; Counter2++)
        {
            BIGMessages[C][Counter2].pMessage = NULL;
            BIGMessages[C][Counter2].pShortMessage = NULL;
        }
    }

    for (C = 0; C < MAX_NUM_BRIEF_MESSAGES; C++)
    {
        BriefMessages[C].pMessage = NULL;
        BriefMessages[C].pShortMessage = NULL;
    }
}

uint16 CMessages::GetGxtStringLength(char* pGxtString)
{
    char* pCurrChar = pGxtString;
    uint16 StringLength = 0;

    while (*pCurrChar != 0)
    {
        StringLength++;
        pCurrChar++;
    }

    return StringLength;
}

void CMessages::GxtStringCopy(char* pDest, char* pSource, uint16 MaxLength)
{
    uint16 loop = 0;

    if (pSource == NULL)
    {
        while (loop < MaxLength - 1)
        {
            pDest[loop] = 0;
            loop++;
        }
    }
    else
    {
        while (loop < MaxLength - 1 && pSource[loop] != 0)
        {
            pDest[loop] = pSource[loop];
            loop++;
        }
    }

    pDest[loop] = 0;
}

bool CMessages::GxtStringCompare(char* pGxtString1, char* pGxtString2, uint16 NumOfCharsToCompare)
{
    uint16 loop = 0;
    uint16 FirstLength, SecondLength;

    FirstLength = GetGxtStringLength(pGxtString1);
    SecondLength = GetGxtStringLength(pGxtString2);

    if (FirstLength != SecondLength && (FirstLength < NumOfCharsToCompare || SecondLength < NumOfCharsToCompare))
        return false;

    while (pGxtString1[loop] != 0 && loop < NumOfCharsToCompare)
    {
        if (pGxtString1[loop] != pGxtString2[loop])
            return false;

        loop++;
    }

    return true;
}

void CMessages::Process()
{
    ZoneScopedN("CMessages::Process");
    for (int32 Row = 0; Row < NUM_BIG_MESSAGE_ROWS; Row++)
        RemoveExpiredMessage(BIGMessages[Row], MAX_NUM_BIG_MESSAGES);
    RemoveExpiredMessage(BriefMessages, MAX_NUM_BRIEF_MESSAGES);
}

void CMessages::Display(bool bBeforeFade)
{
    CRenderZone zone("CMessages::Display");
    uint16 BigMessageRow;
    char StringToDisplay[MAX_GXT_MESSAGE_LENGTH];

    if (bBeforeFade)
    {
        for (BigMessageRow = 0; BigMessageRow < NUM_BIG_MESSAGE_ROWS; BigMessageRow++)
        {
            InsertNumberInString(BIGMessages[BigMessageRow][0].pMessage, BIGMessages[BigMessageRow][0].NumberToInsert, BIGMessages[BigMessageRow][0].NumberToInsert2,
                                 BIGMessages[BigMessageRow][0].NumberToInsert3, BIGMessages[BigMessageRow][0].NumberToInsert4, BIGMessages[BigMessageRow][0].NumberToInsert5,
                                 BIGMessages[BigMessageRow][0].NumberToInsert6, StringToDisplay);

            InsertStringInString(StringToDisplay, BIGMessages[BigMessageRow][0].pShortMessage);
            InsertPlayerControlKeysInString(StringToDisplay);
            CHud::SetBigMessage(StringToDisplay, BigMessageRow);
        }
    }

    if (bBeforeFade == CTheScripts::bDrawSubtitlesBeforeFade)
    {
        InsertNumberInString(BriefMessages[0].pMessage, BriefMessages[0].NumberToInsert, BriefMessages[0].NumberToInsert2, BriefMessages[0].NumberToInsert3,
                             BriefMessages[0].NumberToInsert4, BriefMessages[0].NumberToInsert5, BriefMessages[0].NumberToInsert6, StringToDisplay);

        InsertStringInString(StringToDisplay, BriefMessages[0].pShortMessage);
        InsertPlayerControlKeysInString(StringToDisplay);

        CHud::SetMessage(StringToDisplay);
    }
}

void CMessages::AddMessage(char* pText, uint32 Duration, uint16 Colour)
{
    if (CQueuedMessage* pMessage = FindFreeMessage(BriefMessages, MAX_NUM_BRIEF_MESSAGES))
        SetMessage(*pMessage, pText, Duration, Colour);
}

void CMessages::AddMessageJumpQ(char* pText, uint32 Duration, uint16 Colour)
{
    SetMessage(BriefMessages[0], pText, Duration, Colour);
}

void CMessages::ClearMessages(bool bIgnoreMissionTitle)
{
    int16 C, Counter2;

    for (C = 0; C < NUM_BIG_MESSAGE_ROWS; C++)
    {
        if (!bIgnoreMissionTitle || (C != BIG_MESSAGE_TITLE && C != BIG_MESSAGE_5))
        {
            for (Counter2 = 0; Counter2 < MAX_NUM_BIG_MESSAGES; Counter2++)
            {
                BIGMessages[C][Counter2].pMessage = NULL;
                BIGMessages[C][Counter2].pShortMessage = NULL;
            }
        }
    }

    for (C = 0; C < MAX_NUM_BRIEF_MESSAGES; C++)
    {
        BriefMessages[C].pMessage = NULL;
        BriefMessages[C].pShortMessage = NULL;
    }
}

void CMessages::ClearSmallMessagesOnly()
{
    int16 C;
    for (C = 0; C < MAX_NUM_BRIEF_MESSAGES; C++)
    {
        BriefMessages[C].pMessage = NULL;
        BriefMessages[C].pShortMessage = NULL;
    }
}

void CMessages::AddBigMessage(char* pText, uint32 Duration, uint16 Row)
{
    SetMessage(BIGMessages[Row][0], pText, Duration, 0);
}

void CMessages::InsertNumberInString(char* pOriginalString, int32 NumberToInsert, int32 NumberToInsert2, int32 NumberToInsert3, int32 NumberToInsert4, int32 NumberToInsert5,
                                     int32 NumberToInsert6, char* pNewString)
{
    char NumberAsAsciiString[10];
    char NumberAsGxtString[10];
    uint32 NumberStringLength, OriginalStringLength, UpdatedStringLength;
    uint32 CharLoop, NewCharLoop, NumberCharLoop;
    char* pCurrChar;
    uint8 NumberOfNumbersInserted;

    if (pOriginalString == NULL)
    {
        pNewString[0] = 0;
        return;
    }

    NumberOfNumbersInserted = 0;
    StrPrintf(NumberAsAsciiString, "%d", NumberToInsert);
    NumberStringLength = (uint32)strlen(NumberAsAsciiString);
    AsciiToGxtChar(NumberAsAsciiString, NumberAsGxtString);

    OriginalStringLength = 0;
    pCurrChar = pOriginalString;
    while (*pCurrChar != 0)
    {
        OriginalStringLength++;
        pCurrChar++;
    }

    UpdatedStringLength = OriginalStringLength;

    NewCharLoop = 0;
    CharLoop = 0;
    while (CharLoop < UpdatedStringLength)
    {
        if (pOriginalString[CharLoop] == '~' && pOriginalString[CharLoop + 1] == '1' && pOriginalString[CharLoop + 2] == '~')
        {
            CharLoop += 3;
            for (NumberCharLoop = 0; NumberCharLoop < NumberStringLength; NumberCharLoop++)
            {
                pNewString[NewCharLoop++] = NumberAsGxtString[NumberCharLoop];
            }

            NumberOfNumbersInserted++;

            switch (NumberOfNumbersInserted)
            {
                case 1:
                    StrPrintf(NumberAsAsciiString, "%d", NumberToInsert2);
                    break;
                case 2:
                    StrPrintf(NumberAsAsciiString, "%d", NumberToInsert3);
                    break;
                case 3:
                    StrPrintf(NumberAsAsciiString, "%d", NumberToInsert4);
                    break;
                case 4:
                    StrPrintf(NumberAsAsciiString, "%d", NumberToInsert5);
                    break;
                case 5:
                    StrPrintf(NumberAsAsciiString, "%d", NumberToInsert6);
                    break;
            }

            NumberStringLength = (uint32)strlen(NumberAsAsciiString);
            AsciiToGxtChar(NumberAsAsciiString, NumberAsGxtString);
        }
        else
        {
            pNewString[NewCharLoop++] = pOriginalString[CharLoop++];
        }
    }

    pNewString[NewCharLoop] = 0;
}

void CMessages::InsertStringInString(char* pBigString, char* pSmallString)
{
    char TotalString[MAX_GXT_MESSAGE_LENGTH];
    uint8 NumberOfSubstringsInserted;
    uint16 BigStringLength, SmallStringLength, TotalLength;
    uint16 CharLoop, NewCharLoop, SmallStringCharLoop;
    char* pCurrChar;

    if (pBigString == NULL || pSmallString == NULL)
        return;

    pCurrChar = pBigString;
    BigStringLength = 0;
    SmallStringLength = 0;
    while (*pCurrChar != 0)
    {
        BigStringLength++;
        pCurrChar++;
    }

    pCurrChar = pSmallString;
    while (*pCurrChar != 0)
    {
        SmallStringLength++;
        pCurrChar++;
    }

    TotalLength = (BigStringLength + SmallStringLength);

    NumberOfSubstringsInserted = 0;
    CharLoop = 0;
    NewCharLoop = 0;
    while (NewCharLoop < TotalLength)
    {
        if (pBigString[CharLoop] == '~' && pBigString[CharLoop + 1] == 'a' && pBigString[CharLoop + 2] == '~')
        {
            NumberOfSubstringsInserted++;
            CharLoop += 3;

            for (SmallStringCharLoop = 0; SmallStringCharLoop < SmallStringLength; SmallStringCharLoop++)
            {
                TotalString[NewCharLoop++] = pSmallString[SmallStringCharLoop];
            }
        }
        else
        {
            TotalString[NewCharLoop++] = pBigString[CharLoop++];
        }
    }

    TotalString[NewCharLoop] = 0;

    for (NewCharLoop = 0; NewCharLoop < TotalLength; NewCharLoop++)
    {
        pBigString[NewCharLoop] = TotalString[NewCharLoop];
    }

    while (NewCharLoop < MAX_GXT_MESSAGE_LENGTH)
    {
        pBigString[NewCharLoop] = 0;
        NewCharLoop++;
    }
}

void CMessages::InsertPlayerControlKeysInString(char* pString)
{
    char TotalString[MAX_GXT_MESSAGE_LENGTH];
    char KeyString[MAX_GXT_MESSAGE_LENGTH];
    uint16 StringLength, TotalLength, KeyLength, NameLength;
    uint16 CharLoop, NewCharLoop, Action, KeyLoop;
    bool Found;

    if (pString == NULL)
        return;

    char* pCurrChar;
    StringLength = 0;
    pCurrChar = pString;
    while (*pCurrChar != 0)
    {
        StringLength++;
        pCurrChar++;
    }

    memset(KeyString, 0, sizeof(KeyString));

    NewCharLoop = 0;
    CharLoop = 0;
    while (CharLoop < StringLength)
    {
        if (pString[CharLoop] == '~' && pString[CharLoop + 1] == 'k' && pString[CharLoop + 2] == '~')
        {
            CharLoop += 4;
            Found = false;

            for (Action = 0; Action < NUM_OF_CONTROLLER_ACTIONS && !Found; Action++)
            {
                pCurrChar = ControlsManager.m_arrControllerActionName[Action];
                NameLength = 0;
                while (*pCurrChar != 0)
                {
                    NameLength++;
                    pCurrChar++;
                }

                if (NameLength > 0 && GxtStringCompare(&pString[CharLoop], ControlsManager.m_arrControllerActionName[Action], NameLength) && pString[CharLoop + NameLength] == '~')
                {
                    Found = true;
                    ControlsManager.GetGxtStringOfCommandKeys(Action, KeyString, MAX_GXT_MESSAGE_LENGTH);
                    CharLoop += NameLength + 1;
                    KeyLength = GetGxtStringLength(KeyString);

                    for (KeyLoop = 0; KeyLoop < KeyLength; KeyLoop++)
                    {
                        if (NewCharLoop < MAX_GXT_MESSAGE_LENGTH - 1)
                            TotalString[NewCharLoop++] = KeyString[KeyLoop];
                        KeyString[KeyLoop] = 0;
                    }
                }
            }
        }
        else if (NewCharLoop < MAX_GXT_MESSAGE_LENGTH - 1)
        {
            TotalString[NewCharLoop++] = pString[CharLoop++];
        }
        else
            break;
    }

    TotalString[NewCharLoop] = 0;
    TotalLength = GetGxtStringLength(TotalString);

    for (NewCharLoop = 0; NewCharLoop < TotalLength; NewCharLoop++)
    {
        pString[NewCharLoop] = TotalString[NewCharLoop];
    }

    while (NewCharLoop < MAX_GXT_MESSAGE_LENGTH)
    {
        pString[NewCharLoop] = 0;
        NewCharLoop++;
    }
}

void CMessages::AddMessageWithNumber(char* pText, uint32 Duration, uint16 Colour, int32 NumToInsert, int32 NumToInsert2, int32 NumToInsert3, int32 NumToInsert4, int32 NumToInsert5,
                                     int32 NumToInsert6)
{
    if (CQueuedMessage* pMessage = FindFreeMessage(BriefMessages, MAX_NUM_BRIEF_MESSAGES))
        SetMessage(*pMessage, pText, Duration, Colour, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6);
}

void CMessages::AddMessageJumpQWithNumber(char* pText, uint32 Duration, uint16 Colour, int32 NumToInsert, int32 NumToInsert2, int32 NumToInsert3, int32 NumToInsert4,
                                          int32 NumToInsert5, int32 NumToInsert6)
{
    SetMessage(BriefMessages[0], pText, Duration, Colour, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6);
}

void CMessages::AddBigMessageWithNumber(char* pText, uint32 Duration, uint16 Row, int32 NumToInsert, int32 NumToInsert2, int32 NumToInsert3, int32 NumToInsert4, int32 NumToInsert5,
                                        int32 NumToInsert6)
{
    SetMessage(BIGMessages[Row][0], pText, Duration, 0, NumToInsert, NumToInsert2, NumToInsert3, NumToInsert4, NumToInsert5, NumToInsert6);
}

void CMessages::AddMessageJumpQWithString(char* pText, uint32 Duration, uint16 Colour, char* pShortText)
{
    SetMessage(BriefMessages[0], pText, Duration, Colour, -1, -1, -1, -1, -1, -1, pShortText);
}

void CMessages::ClearThisPrint(char* pText)
{
    RemoveMessagesWithText(BriefMessages, MAX_NUM_BRIEF_MESSAGES, pText);
}

void CMessages::ClearThisBigPrintNow(uint32 Row)
{
    if (BIGMessages[Row][0].pMessage != NULL)
    {
        ClearThisBigPrint(BIGMessages[Row][0].pMessage);
    }

    CHud::m_BigMessage[Row][0] = 0;
    BigMessageInUse[Row] = 0.0f;
}

void CMessages::ClearThisBigPrint(char* pText)
{
    for (int32 Row = 0; Row < NUM_BIG_MESSAGE_ROWS; Row++)
        RemoveMessagesWithText(BIGMessages[Row], MAX_NUM_BIG_MESSAGES, pText);
}

void CMessages::ClearAllMessagesDisplayedByGame(bool bIgnoreMissionTitle)
{
    ClearMessages(bIgnoreMissionTitle);
    CHud::GetRidOfAllHudMessages(bIgnoreMissionTitle);
}

void CMessages::AddBigMessageQ(char* pText, uint32 Duration, uint16 Row)
{
    if (CQueuedMessage* pMessage = FindFreeMessage(BIGMessages[Row], MAX_NUM_BIG_MESSAGES))
        SetMessage(*pMessage, pText, Duration, 0);
}

void DisplayGameText(const char* szText, int iTime, int iStyle)
{
    if (iStyle < 0 || iStyle >= NUM_BIG_MESSAGE_ROWS || !szText)
        return;
    // AddBigMessage keeps the pointer
    static char s_szText[NUM_BIG_MESSAGE_ROWS][513];
    CMessages::ClearMessages(false);
    StrCopy(s_szText[iStyle], szText);
    CMessages::AddBigMessage(s_szText[iStyle], iTime, (uint16)iStyle);
}

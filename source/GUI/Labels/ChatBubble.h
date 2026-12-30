#pragma once

#define MAX_CHAT_BUBBLES 1004

struct ChatBubbleEntry
{
    bool active;
    char text[640];            // utf-8, 144 characters and the line breaks
    uint32 created, lifespan, color;
    float drawDistance;
    int rows;
};

class CChatBubble
{
public:
    ChatBubbleEntry m_entries[MAX_CHAT_BUBBLES];
    int m_nActive;            // optimisation: the active ones, none to look for usually

    CChatBubble();
    void Add(uint16 player, const char* text, uint32 color, float drawDistance, int lifespan);            // color is rgba as sent by RPC_ChatBubble
    void BeforeRender();
};

extern CChatBubble* pChatBubble;

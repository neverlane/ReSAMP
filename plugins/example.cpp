// an example, not part of the build. How to build it is in docs/plugins.md
// "example" in the console shows or hides a box, "/pos" in the chat tells where you are
#include <resamp_plugin.h>

#include <stdio.h>

class CExamplePlugin final : public IPlugin
{
public:
    const char* GetName() override
    {
        return "example";
    }

    bool OnLoad(IReSAMP* resamp) override
    {
        m_resamp = resamp;
        resamp->GetConsole()->AddCommand("example", "shows or hides the example's box", OnConsoleCommand, this);
        resamp->GetSamp()->AddChatCommand("pos", this, OnChatCommand);
        return true;
    }

    void OnFrame() override
    {
        // the script commands work from the first frame on
        if (!m_thread)
            m_thread = m_resamp->GetScripts()->CreateThread("example");
    }

    // drawing goes here, over the game and sa-mp
    void OnPresent() override
    {
        if (!m_showBox)
            return;
        const uint32_t colour = 0x80FF8000;            // 0xAARRGGBB
        const ReSAMPVertex vertices[] = {
            {20.0f, 20.0f, 0.0f, 0.0f, colour},
            {220.0f, 20.0f, 1.0f, 0.0f, colour},
            {220.0f, 120.0f, 1.0f, 1.0f, colour},
            {20.0f, 120.0f, 0.0f, 1.0f, colour},
        };
        const uint16_t indices[] = {0, 1, 2, 0, 2, 3};
        IRender* render = m_resamp->GetRender();
        render->Begin();
        render->DrawTriangles(nullptr, vertices, 4, indices, 6);
        render->End();
    }

    void OnShutdown() override
    {
        if (m_thread)
            m_thread->Release();
        m_thread = nullptr;
    }

private:
    static void RESAMP_CALL OnConsoleCommand(void* user, const char*, const char*)
    {
        CExamplePlugin* plugin = (CExamplePlugin*)user;
        plugin->m_showBox = !plugin->m_showBox;
        plugin->m_resamp->GetConsole()->Print(plugin->m_showBox ? "* example: shown" : "* example: hidden");
    }

    static void RESAMP_CALL OnChatCommand(void* owner, const char*, const char*)
    {
        ((CExamplePlugin*)owner)->TellPosition();
    }

    void TellPosition()
    {
        IEntities* entities = m_resamp->GetEntities();
        float pos[3];
        if (!m_thread || !entities->GetPosition(RESAMP_ENTITY_PED, entities->GetPlayerPed(), pos))
            return;
        char text[128];
        snprintf(text, sizeof(text), "you are at %.1f %.1f %.1f", pos[0], pos[1], pos[2]);
        // sampfuncs' 0AF8, a message in the chat: the text, its colour and the end of the arguments
        const ReSAMPArg args[] = {ReSAMPArg::String(text), ReSAMPArg::Int(-1), ReSAMPArg::End()};
        m_thread->Call(0x0AF8, args, 3);
    }

    IReSAMP* m_resamp = nullptr;
    IScriptThread* m_thread = nullptr;
    bool m_showBox = false;
};

RESAMP_PLUGIN(CExamplePlugin)

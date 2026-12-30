#pragma once

bool SharedRasterPluginAttach();            // before the engine starts, with the other plugins

rw::TexDictionary* RwTexDictionaryGtaStreamRead(rw::Stream* pStream);

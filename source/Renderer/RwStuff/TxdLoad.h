// TxdLoad.cpp's texture dictionary readers
#pragma once

rw::TexDictionary* RwTexDictionaryGtaStreamRead(rw::Stream* pStream);
rw::TexDictionary* RwTexDictionaryGtaStreamRead1(rw::Stream* pStream);
rw::TexDictionary* RwTexDictionaryGtaStreamRead2(rw::Stream* pStream, rw::TexDictionary* texDict);

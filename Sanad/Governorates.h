// Governorates.h - the 27 Egyptian governorates. `key` (English) is the value stored in the database.
#pragma once
#include "Loc.h"
#include <string>
#include <vector>

struct Gov { const wchar_t* key; const wchar_t* ar; const wchar_t* fr; };

inline const std::vector<Gov>& Governorates() {
    static const std::vector<Gov> v = {
        { L"Cairo", L"\u0627\u0644\u0642\u0627\u0647\u0631\u0629", L"Le Caire" },{ L"Giza", L"\u0627\u0644\u062C\u064A\u0632\u0629", L"Gizeh" },
        { L"Alexandria", L"\u0627\u0644\u0625\u0633\u0643\u0646\u062F\u0631\u064A\u0629", L"Alexandrie" },{ L"Qalyubia", L"\u0627\u0644\u0642\u0644\u064A\u0648\u0628\u064A\u0629", L"Qalyubiya" },
        { L"Port Said", L"\u0628\u0648\u0631\u0633\u0639\u064A\u062F", L"Port-Sa\u00EFd" },{ L"Suez", L"\u0627\u0644\u0633\u0648\u064A\u0633", L"Suez" },
        { L"Dakahlia", L"\u0627\u0644\u062F\u0642\u0647\u0644\u064A\u0629", L"Dakahlia" },{ L"Sharqia", L"\u0627\u0644\u0634\u0631\u0642\u064A\u0629", L"Charqiya" },
        { L"Gharbia", L"\u0627\u0644\u063A\u0631\u0628\u064A\u0629", L"Gharbiya" },{ L"Monufia", L"\u0627\u0644\u0645\u0646\u0648\u0641\u064A\u0629", L"Menoufia" },
        { L"Beheira", L"\u0627\u0644\u0628\u062D\u064A\u0631\u0629", L"Beheira" },{ L"Kafr El Sheikh", L"\u0643\u0641\u0631 \u0627\u0644\u0634\u064A\u062E", L"Kafr el-Cheikh" },
        { L"Damietta", L"\u062F\u0645\u064A\u0627\u0637", L"Damiette" },{ L"Ismailia", L"\u0627\u0644\u0625\u0633\u0645\u0627\u0639\u064A\u0644\u064A\u0629", L"Isma\u00EFlia" },
        { L"Faiyum", L"\u0627\u0644\u0641\u064A\u0648\u0645", L"Fayoum" },{ L"Beni Suef", L"\u0628\u0646\u064A \u0633\u0648\u064A\u0641", L"Beni Souef" },
        { L"Minya", L"\u0627\u0644\u0645\u0646\u064A\u0627", L"Minya" },{ L"Assiut", L"\u0623\u0633\u064A\u0648\u0637", L"Assiout" },
        { L"Sohag", L"\u0633\u0648\u0647\u0627\u062C", L"Sohag" },{ L"Qena", L"\u0642\u0646\u0627", L"Qena" },
        { L"Luxor", L"\u0627\u0644\u0623\u0642\u0635\u0631", L"Louxor" },{ L"Aswan", L"\u0623\u0633\u0648\u0627\u0646", L"Assouan" },
        { L"Red Sea", L"\u0627\u0644\u0628\u062D\u0631 \u0627\u0644\u0623\u062D\u0645\u0631", L"Mer Rouge" },{ L"New Valley", L"\u0627\u0644\u0648\u0627\u062F\u064A \u0627\u0644\u062C\u062F\u064A\u062F", L"Nouvelle Vall\u00E9e" },
        { L"Matrouh", L"\u0645\u0637\u0631\u0648\u062D", L"Marsa Matruh" },{ L"North Sinai", L"\u0634\u0645\u0627\u0644 \u0633\u064A\u0646\u0627\u0621", L"Nord-Sina\u00EF" },
        { L"South Sinai", L"\u062C\u0646\u0648\u0628 \u0633\u064A\u0646\u0627\u0621", L"Sud-Sina\u00EF" },
    };
    return v;
}

inline std::wstring GovName(const std::wstring& key) {
    for (const Gov& g : Governorates()) {
        if (key == g.key) {
            switch (Loc::Current()) { case Lang::Ar: return g.ar; case Lang::Fr: return g.fr; default: return g.key; }
        }
    }
    return key;
}
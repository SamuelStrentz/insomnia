// Liste de raccourcis Windows (clic droit sur l'icône épinglée dans la barre des tâches).
// Fichier volontairement indépendant de JuceHeader.h : les en-têtes Windows entrent
// en conflit avec « using namespace juce ».

#include <juce_core/juce_core.h>
#include "JumpList.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shobjidl.h>
 #include <shlwapi.h>

 #pragma comment (lib, "ole32.lib")
 #pragma comment (lib, "shell32.lib")
 #pragma comment (lib, "shlwapi.lib")

namespace
{
    // PKEY_Title, défini ici pour éviter de dépendre de propkey.h / INITGUID
    const PROPERTYKEY titleKey = { { 0xF29F85E0, 0x4FF9, 0x1068, { 0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9 } }, 2 };

    template <typename T>
    struct ComPtr
    {
        T* p = nullptr;
        ~ComPtr() { if (p != nullptr) p->Release(); }
        T** operator&() { return &p; }
        T* operator->() const { return p; }
        explicit operator bool() const { return p != nullptr; }
    };

    /** Raccourci vers Insomnia.exe "chemin du projet", titré avec le nom du projet. */
    bool addLink (IObjectCollection& collection, const juce::String& exe, const juce::File& project)
    {
        ComPtr<IShellLinkW> link;
        if (FAILED (CoCreateInstance (CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS (&link))))
            return false;

        link->SetPath (exe.toWideCharPointer());
        link->SetArguments (("\"" + project.getFullPathName() + "\"").toWideCharPointer());
        link->SetIconLocation (exe.toWideCharPointer(), 0);
        link->SetDescription (project.getFullPathName().substring (0, 250).toWideCharPointer());

        ComPtr<IPropertyStore> props;
        if (FAILED (link->QueryInterface (IID_PPV_ARGS (&props))))
            return false;

        PROPVARIANT pv;
        PropVariantInit (&pv);
        pv.vt = VT_LPWSTR;

        if (FAILED (SHStrDupW (project.getFileNameWithoutExtension().toWideCharPointer(), &pv.pwszVal)))
            return false;

        const bool ok = SUCCEEDED (props->SetValue (titleKey, pv)) && SUCCEEDED (props->Commit());
        PropVariantClear (&pv);

        return ok && SUCCEEDED (collection.AddObject (link.p));
    }
}

void JumpList::update (const juce::StringArray& recentProjects)
{
    const auto comInit = CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED);

    {
        ComPtr<ICustomDestinationList> list;
        if (FAILED (CoCreateInstance (CLSID_DestinationList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS (&list))))
            return;

        UINT maxSlots = 0;
        ComPtr<IObjectArray> removed;
        if (FAILED (list->BeginList (&maxSlots, IID_PPV_ARGS (&removed))))
            return;

        ComPtr<IObjectCollection> collection;
        if (FAILED (CoCreateInstance (CLSID_EnumerableObjectCollection, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS (&collection))))
        {
            list->AbortList();
            return;
        }

        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
        int added = 0;

        for (auto& path : recentProjects)
        {
            juce::File f (path);

            if (f.existsAsFile() && added < (int) juce::jmax (1u, maxSlots) && addLink (*collection.p, exe, f))
                ++added;
        }

        if (added > 0)
        {
            ComPtr<IObjectArray> items;
            if (SUCCEEDED (collection->QueryInterface (IID_PPV_ARGS (&items))))
                list->AppendCategory (L"Projets récents", items.p);
        }

        list->CommitList();
    }

    if (SUCCEEDED (comInit))
        CoUninitialize();
}

#else

void JumpList::update (const juce::StringArray&) {}

#endif

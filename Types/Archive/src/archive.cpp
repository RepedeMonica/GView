#include "archive.hpp"
#include <algorithm>

#ifdef GetObject
#undef GetObject
#endif

using namespace AppCUI;
using namespace AppCUI::Utils;
using namespace AppCUI::Controls;
using namespace GView;
using namespace GView::View;

constexpr uint8 SEVEN_Z_SIGNATURE[] = {
    0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C
};

GVIEW_PLUGIN_ENTRY_POINTS{
PLUGIN_EXPORT bool Validate(const BufferView& buf, const std::string_view& extension)
{
    struct Magic {
        uint8 bytes[6];
    };

    CHECK(buf.GetLength() >= sizeof(Magic), false, "");

    auto magic = buf.GetObject<Magic>(0);
    CHECK(magic.IsValid(), false, "");

    return std::equal(
        magic->bytes,
        magic->bytes + 6,
        SEVEN_Z_SIGNATURE
    );
}

PLUGIN_EXPORT TypeInterface* CreateInstance()
{
    return new GView::Type::Archive::ArchiveFile();
}

PLUGIN_EXPORT bool PopulateWindow(Reference<WindowInterface> win)
{
    auto archive = win->GetObject()->GetContentType<GView::Type::Archive::ArchiveFile>();

    CHECK(archive->Update(), false, "");

    // Create Container Viewer
    ContainerViewer::Settings settings;

    settings.SetPathSeparator((char16)'/');

    settings.SetColumns({
        "n:&Filename,a:l,w:80",
        "n:&Type,a:l,w:15",
        "n:&Compressed Size,a:r,w:20",
        "n:&Uncompressed Size,a:r,w:20"
    });

    settings.SetEnumerateCallback(archive.ToObjectRef<ContainerViewer::EnumerateInterface>());
    settings.SetOpenItemCallback(archive.ToObjectRef<ContainerViewer::OpenItemInterface>());

    win->CreateViewer(settings);

    // Create Buffer Viewer
    BufferViewer::Settings bufferSettings{};

    archive->selectionZoneInterface =
        win->GetSelectionZoneInterfaceFromViewerCreation(
            bufferSettings
        );

    return true;
}

PLUGIN_EXPORT void UpdateSettings(IniSection sect)
{
    sect["Pattern"] = "magic:37 7A BC AF 27 1C";
    sect["Extension"] = "7z";
    sect["Priority"] = 1;
    sect["Description"] = "Archive file format (*.7z)";
}

}
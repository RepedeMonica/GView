#include "archive.hpp"

#include <filesystem>
#include <exception>

namespace GView::Type::Archive
{

bool ArchiveFile::Update()
{
    CHECK(obj->GetObjectType() == GView::Object::Type::File, false, "Expected an archive file!");

    try {
        reader.reset();
        library.reset();

        library = std::make_unique<bit7z::Bit7zLibrary>();

        auto path = std::filesystem::path{
            obj->GetPath()
        }.u8string();

        std::string archivePath(reinterpret_cast<const char*>(path.data()), path.size());
        reader = std::make_unique<bit7z::BitArchiveReader>(*library, archivePath, bit7z::BitFormat::SevenZip);

        return true;
    }
    catch (const std::exception& e) {
        RETURNERROR(false, "%s", e.what());
    }
}

bool ArchiveFile::BeginIteration(
    std::u16string_view path,
    AppCUI::Controls::TreeViewItem parent)
{
    CHECK(reader != nullptr, false, "");

    currentItemIndex = 0;

    return path.empty() && reader->itemsCount() > 0;
}

bool ArchiveFile::PopulateItem(
    AppCUI::Controls::TreeViewItem item)
{
    CHECK(reader != nullptr, false, "");

    CHECK(currentItemIndex < reader->itemsCount(), false, "");

    try {
        auto entry = reader->itemAt(currentItemIndex);
        auto path = entry.path();

        std::u8string_view filename(
            reinterpret_cast<const char8_t*>(path.data()),
            path.size()
        );

        NumericFormatter formatter;

        const NumericFormat format{
            NumericFormatFlags::None, 10
        };

        item.SetText(filename);
        item.SetText(1, entry.isDir() ? "Directory" : "File");
        item.SetText(2, formatter.ToString(entry.packSize(), format));
        item.SetText(3, formatter.ToString(entry.size(), format));
        item.SetExpandable(false);
        item.SetData(currentItemIndex);

        currentItemIndex++;

        return currentItemIndex < reader->itemsCount();
    }
    catch (const std::exception& e) {
        RETURNERROR(false, "%s", e.what());
    }
}

void ArchiveFile::OnOpenItem(
    std::u16string_view path,
    AppCUI::Controls::TreeViewItem item)
{
}

GView::Utils::JsonBuilderInterface*
ArchiveFile::GetSmartAssistantContext(
    const std::string_view& prompt,
    std::string_view displayPrompt)
{
    auto builder =
        GView::Utils::JsonBuilderInterface::Create();

    builder->AddU16String("Name", obj->GetName());
    builder->AddUInt("ContentSize", obj->GetData().GetSize());

    if (reader) {
        builder->AddUInt(
            "EntriesCount",
            reader->itemsCount()
        );
    }

    return builder;
}

}
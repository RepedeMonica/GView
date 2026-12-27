#include "archive.hpp"

#include <filesystem>
#include <exception>
#include <algorithm>
#include <map>
#include <utility>

#ifdef MessageBox
#undef MessageBox
#endif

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
        BuildTree();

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
    CHECK(!nodes.empty(), false, "");

    currentItemIndex = 0;

    if (path.empty())
    {
        currentParentIndex = 0;
    }
    else
    {
        const auto index =
            parent.GetData(static_cast<uint64>(-1));

        CHECK(index < nodes.size(), false, "");

        currentParentIndex =
            static_cast<uint32>(index);
    }

    return !nodes[currentParentIndex].children.empty();
}

bool ArchiveFile::PopulateItem(
    AppCUI::Controls::TreeViewItem item)
{
    CHECK(reader != nullptr, false, "");
    CHECK(currentParentIndex < nodes.size(), false, "");

    const auto& children =
        nodes[currentParentIndex].children;

    CHECK(currentItemIndex < children.size(), false, "");

    try {
        const auto nodeIndex = children[currentItemIndex];
        const auto& node = nodes[nodeIndex];

        const std::u8string_view name(reinterpret_cast<const char8_t*>(node.name.data()), node.name.size());

        item.SetText(name);
        item.SetText(1, node.isDirectory ? "Directory" : "File");
        item.SetPriority(node.isDirectory);
        item.SetExpandable(node.isDirectory && !node.children.empty());

        if (node.isDirectory)
        {
            item.SetText(2, "-");
            item.SetText(3, "-");
        }
        else
        {
            auto entry = reader->itemAt(node.archiveIndex);

            NumericFormatter formatter;

            const NumericFormat format{
                NumericFormatFlags::None, 10
            };

            if (reader->isSolid())
            {
                item.SetText(2, "N/A");
            }
            else
            {
                item.SetText(2, formatter.ToString(entry.packSize(), format));
            }

            item.SetText(3, formatter.ToString(entry.size(), format));
        }

        item.SetData(nodeIndex);

        currentItemIndex++;

        return currentItemIndex < children.size();
    }
    catch (const std::exception& e) {
        RETURNERROR(false, "%s", e.what());
    }
}

void ArchiveFile::OnOpenItem(
    std::u16string_view path,
    AppCUI::Controls::TreeViewItem item)
{
    CHECKRET(reader != nullptr, "");
    CHECKRET(item.GetParent().GetHandle() != InvalidItemHandle, "");
    const auto nodeIndex = item.GetData(static_cast<uint64>(-1));
    CHECKRET(nodeIndex < nodes.size(), "");

    const auto& node = nodes[nodeIndex];

    if (node.isDirectory) {
        return;
    }

    const auto index = node.archiveIndex;

    CHECKRET(index < reader->itemsCount(), "");

    try {
        auto entry = reader->itemAt(static_cast<uint32>(index));

        // Directories cannot be extracted as individual files.
        if (entry.isDir()) {
            return;
        }

        if (entry.isEncrypted()) {
            Dialogs::MessageBox::ShowError("Error!", "Encrypted files are not supported yet!");
            return;
        }

        const auto size = entry.size();

        // Limit memory usage when extracting large files.
        constexpr uint64 MAX_FILE_SIZE = 256ULL * 1024 * 1024;

        if (size > MAX_FILE_SIZE) {
            Dialogs::MessageBox::ShowError("Error!", "File is too large to open in memory!");
            return;
        }

        if (size == 0) {
            Dialogs::MessageBox::ShowError("Information", "The selected file is empty!");
            return;
        }

        // Allocate memory for the decompressed file.
        Buffer buffer;
        buffer.Resize(static_cast<size_t>(size));
        CHECKRET(buffer.GetLength() == size, "");

        // Extract the file directly into the GView buffer.
        reader->extractTo(
            reinterpret_cast<bit7z::byte_t*>(buffer.GetData()),
            buffer.GetLength(),
            static_cast<uint32>(index)
        );

        // Retrieve the file name.
        const auto entryName = entry.name();

        const std::u8string_view name(
            reinterpret_cast<const char8_t*>(entryName.data()),
            entryName.size()
        );

        // Construct the virtual path.
        std::u16string virtualPath{obj->GetPath()};

        virtualPath.append(u".drop");

        virtualPath.push_back(static_cast<char16_t>(std::filesystem::path::preferred_separator));

        LocalUnicodeStringBuilder<1024> ub;

        CHECKRET(ub.Set(name), "");

        virtualPath.append(ub.ToStringView());

        // Open the extracted file in GView.
        GView::App::OpenBuffer(
            buffer,
            name,
            virtualPath,
            GView::App::OpenMethod::BestMatch,
            "",
            AppCUI::Application::GetCurrentWindow(),
            "extraction and decompression"
        );
    }
    catch (const std::exception& e) {
        Dialogs::MessageBox::ShowError("Error!", e.what());
    }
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

void ArchiveFile::BuildTree()
{
    nodes.clear();

    // Create the root node.
    nodes.emplace_back();
    nodes[0].isDirectory = true;

    std::map<std::pair<uint32, std::string>, uint32> directories;

    for (uint32 i = 0; i < reader->itemsCount(); i++)
    {
        auto entry = reader->itemAt(i);
        std::string path = entry.path();

        // Normalize path separators.
        std::replace(path.begin(), path.end(), '\\', '/');

        while (!path.empty() && path.back() == '/') {
            path.pop_back();
        }

        uint32 parentIndex = 0;
        size_t start = 0;

        while (start < path.size())
        {
            const auto separator = path.find('/', start);
            const bool last = separator == std::string::npos;
            const auto name = path.substr(start, last ? std::string::npos : separator - start);

            if (!name.empty())
            {
                const bool isDirectory = !last || entry.isDir();

                if (isDirectory)
                {
                    auto key = std::make_pair(parentIndex, name);
                    auto existing = directories.find(key);

                    if (existing != directories.end())
                    {
                        parentIndex = existing->second;
                    }
                    else
                    {
                        const uint32 nodeIndex = static_cast<uint32>(nodes.size());
                        ArchiveNode node;

                        node.name = name;
                        node.isDirectory = true;
                        nodes.push_back(std::move(node));
                        nodes[parentIndex].children.push_back(nodeIndex);
                        directories.emplace(key, nodeIndex);
                        parentIndex = nodeIndex;
                    }
                }
                else
                {
                    const uint32 nodeIndex = static_cast<uint32>(nodes.size());

                    ArchiveNode node;

                    node.name = name;
                    node.isDirectory = false;
                    node.archiveIndex = i;
                    nodes.push_back(std::move(node));
                    nodes[parentIndex].children.push_back(nodeIndex);
                }
            }

            if (last) {
                break;
            }

            start = separator + 1;
        }
    }
}

}
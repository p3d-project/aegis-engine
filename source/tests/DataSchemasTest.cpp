#include "dialogueTypes_generated.h"
#include "mapTypes_generated.h"
#include "modelMeta_generated.h"
#include "utils/FlatBufferLoader.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <gtest/gtest.h>
#include <random>
#include <string>
#include <vector>

namespace
{
class ScopedTempFile
{
  public:
    explicit ScopedTempFile(const std::string& prefix)
    {
        static std::atomic<std::uint64_t> counter{0};
        const auto id = counter.fetch_add(1, std::memory_order_relaxed);
        const auto stamp = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        const auto randVal = static_cast<std::uint64_t>(std::random_device{}());
        const std::filesystem::path dir = std::filesystem::temp_directory_path();
        path_ = (dir / (prefix + "_" + std::to_string(stamp) + "_" + std::to_string(randVal) + "_" +
                        std::to_string(id) + ".bin"))
                    .string();
    }

    ~ScopedTempFile()
    {
        if (!path_.empty())
        {
            std::error_code ec;
            std::filesystem::remove(path_, ec);
        }
    }

    ScopedTempFile(const ScopedTempFile&) = delete;
    ScopedTempFile& operator=(const ScopedTempFile&) = delete;

    bool writeBytes(const void* data, std::size_t size) const
    {
        std::FILE* f = std::fopen(path_.c_str(), "wb");
        if (f == nullptr)
        {
            return false;
        }
        const bool ok = (size == 0) || (std::fwrite(data, 1u, size, f) == size);
        std::fclose(f);
        return ok;
    }

    const std::string& path() const
    {
        return path_;
    }

  private:
    std::string path_;
};
} // namespace

TEST(DataSchemasTest, ModelMetaKeyLookupRoundTrip)
{
    flatbuffers::FlatBufferBuilder fbb;

    std::vector<flatbuffers::Offset<Types::ModelTextureSlot>> textures;
    textures.push_back(Types::CreateModelTextureSlotDirect(fbb, "tex0", 64, 64, false));
    textures.push_back(Types::CreateModelTextureSlotDirect(fbb, "tex1", 64, 32, true));

    std::vector<flatbuffers::Offset<Types::ModelClip>> clips;
    clips.push_back(Types::CreateModelClipDirect(fbb, "walk", 2));
    clips.push_back(Types::CreateModelClipDirect(fbb, "idle", 0));

    auto meta = Types::CreateModelMeta(fbb,
                                       fbb.CreateString("makoto"),
                                       fbb.CreateString("makoto.bin"),
                                       fbb.CreateVector(textures),
                                       fbb.CreateVectorOfSortedTables(&clips));
    fbb.Finish(meta);

    ScopedTempFile tmpFile("aegis_test_model_meta");
    ASSERT_TRUE(tmpFile.writeBytes(fbb.GetBufferPointer(), fbb.GetSize()));

    std::vector<std::uint8_t> buf;
    const auto* loaded = aegis::io::loadFlatBuffer<Types::ModelMeta>(tmpFile.path(), Types::VerifyModelMetaBuffer, buf);
    ASSERT_NE(loaded, nullptr);
    EXPECT_STREQ(loaded->name()->c_str(), "makoto");
    ASSERT_EQ(loaded->textures()->size(), 2u);
    EXPECT_EQ(loaded->textures()->Get(1)->height(), 32);
    EXPECT_TRUE(loaded->textures()->Get(1)->is_rgba());

    const auto* idleClip = loaded->clips()->LookupByKey("idle");
    ASSERT_NE(idleClip, nullptr);
    EXPECT_EQ(idleClip->index(), 0);
    const auto* walkClip = loaded->clips()->LookupByKey("walk");
    ASSERT_NE(walkClip, nullptr);
    EXPECT_EQ(walkClip->index(), 2);
    EXPECT_EQ(loaded->clips()->LookupByKey("missing"), nullptr);
}

TEST(DataSchemasTest, LoadFlatBufferRejectsMissingEmptyTruncatedAndCorruptFiles)
{
    const std::vector<std::uint8_t> sentinel = {0xAA, 0xBB, 0xCC, 0xDD};

    // Missing file
    {
        ScopedTempFile missingFile("aegis_test_missing_fb");
        std::vector<std::uint8_t> buf = sentinel;
        EXPECT_EQ(aegis::io::loadFlatBuffer<Types::ModelMeta>(missingFile.path(), Types::VerifyModelMetaBuffer, buf),
                  nullptr);
        EXPECT_EQ(buf, sentinel);
    }

    // 0-byte file
    {
        ScopedTempFile emptyFile("aegis_test_empty_fb");
        ASSERT_TRUE(emptyFile.writeBytes(nullptr, 0));
        std::vector<std::uint8_t> buf = sentinel;
        EXPECT_EQ(aegis::io::loadFlatBuffer<Types::ModelMeta>(emptyFile.path(), Types::VerifyModelMetaBuffer, buf),
                  nullptr);
        EXPECT_EQ(buf, sentinel);
    }

    // Truncated valid FlatBuffer
    {
        flatbuffers::FlatBufferBuilder fbb;
        auto meta = Types::CreateModelMeta(fbb, fbb.CreateString("makoto"), fbb.CreateString("makoto.bin"));
        fbb.Finish(meta);
        ASSERT_GT(fbb.GetSize(), 8u);

        ScopedTempFile truncatedFile("aegis_test_truncated_fb");
        ASSERT_TRUE(truncatedFile.writeBytes(fbb.GetBufferPointer(), fbb.GetSize() / 2));
        std::vector<std::uint8_t> buf = sentinel;
        EXPECT_EQ(aegis::io::loadFlatBuffer<Types::ModelMeta>(truncatedFile.path(), Types::VerifyModelMetaBuffer, buf),
                  nullptr);
        EXPECT_EQ(buf, sentinel);
    }

    // Corrupt bytes
    {
        ScopedTempFile corruptFile("aegis_test_corrupt_fb");
        const std::uint8_t corruptBytes[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xDE, 0xAD, 0xBE, 0xEF, 0x12, 0x34};
        ASSERT_TRUE(corruptFile.writeBytes(corruptBytes, sizeof(corruptBytes)));
        std::vector<std::uint8_t> buf = sentinel;
        EXPECT_EQ(aegis::io::loadFlatBuffer<Types::ModelMeta>(corruptFile.path(), Types::VerifyModelMetaBuffer, buf),
                  nullptr);
        EXPECT_EQ(buf, sentinel);
    }
}

TEST(DataSchemasTest, DialogueGraphKeyLookupRoundTrip)
{
    flatbuffers::FlatBufferBuilder fbb;

    std::vector<flatbuffers::Offset<Types::DialogueSpriteDef>> sprites;
    sprites.push_back(Types::CreateDialogueSpriteDefDirect(fbb, 3, 0, 128, 0, 2, "graphics/Busts/yukari/", 8, 0));

    std::vector<flatbuffers::Offset<Types::DialogueBustDef>> busts;
    busts.push_back(Types::CreateDialogueBustDefDirect(fbb, 1, "yukari_neutral", &sprites));

    std::vector<flatbuffers::Offset<Types::DialogueChoiceDef>> choices;
    choices.push_back(Types::CreateDialogueChoiceDefDirect(fbb, "Yes", false, 1));

    std::vector<flatbuffers::Offset<Types::DialogueNodeDef>> nodes;
    nodes.push_back(Types::CreateDialogueNodeDefDirect(fbb, 0, "Yukari", "Hello!", 1, -1, -1, &choices));
    nodes.push_back(Types::CreateDialogueNodeDefDirect(fbb, 1, "Akihiko", "Hi!", -1, 0, -1, nullptr));

    auto graph = Types::CreateDialogueGraph(fbb,
                                            fbb.CreateString("demo"),
                                            0,
                                            fbb.CreateVectorOfSortedTables(&busts),
                                            fbb.CreateVectorOfSortedTables(&nodes));
    fbb.Finish(graph);

    flatbuffers::Verifier verifier(fbb.GetBufferPointer(), fbb.GetSize());
    ASSERT_TRUE(Types::VerifyDialogueGraphBuffer(verifier));

    const auto* loaded = Types::GetDialogueGraph(fbb.GetBufferPointer());
    ASSERT_NE(loaded, nullptr);
    EXPECT_EQ(loaded->start_node(), 0);

    const auto* bust = loaded->busts()->LookupByKey(1);
    ASSERT_NE(bust, nullptr);
    EXPECT_STREQ(bust->name()->c_str(), "yukari_neutral");

    const auto* node0 = loaded->nodes()->LookupByKey(0);
    ASSERT_NE(node0, nullptr);
    EXPECT_STREQ(node0->speaker()->c_str(), "Yukari");
    ASSERT_EQ(node0->choices()->size(), 1u);
    EXPECT_EQ(node0->choices()->Get(0)->next_node(), 1);
}

TEST(DataSchemasTest, CollisionMapZeroCopyTilesRoundTrip)
{
    flatbuffers::FlatBufferBuilder fbb;
    const std::vector<std::uint16_t> tiles = {0, 1, 400, 1, 0, 603};
    auto map = Types::CreateCollisionMapDirect(fbb, "test_room", 3, 2, &tiles);
    fbb.Finish(map);

    flatbuffers::Verifier verifier(fbb.GetBufferPointer(), fbb.GetSize());
    ASSERT_TRUE(Types::VerifyCollisionMapBuffer(verifier));

    const auto* loaded = Types::GetCollisionMap(fbb.GetBufferPointer());
    ASSERT_NE(loaded, nullptr);
    EXPECT_STREQ(loaded->name()->c_str(), "test_room");
    EXPECT_EQ(loaded->width(), 3u);
    EXPECT_EQ(loaded->height(), 2u);
    ASSERT_EQ(loaded->tiles()->size(), 6u);
    EXPECT_EQ(loaded->tiles()->data()[2], 400u);
    EXPECT_EQ(loaded->tiles()->data()[5], 603u);
}

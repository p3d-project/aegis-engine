#include "dialogueTypes_generated.h"
#include "mapTypes_generated.h"
#include "modelMeta_generated.h"
#include "utils/FlatBufferLoader.hpp"

#include <cstdio>
#include <filesystem>
#include <gtest/gtest.h>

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

    const std::string tmpPath = (std::filesystem::temp_directory_path() / "aegis_test_model_meta.bin").generic_string();
    FILE* f = std::fopen(tmpPath.c_str(), "wb");
    ASSERT_NE(f, nullptr);
    ASSERT_EQ(std::fwrite(fbb.GetBufferPointer(), 1, fbb.GetSize(), f), fbb.GetSize());
    std::fclose(f);

    std::vector<std::uint8_t> buf;
    const auto* loaded = aegis::io::loadFlatBuffer<Types::ModelMeta>(tmpPath, Types::VerifyModelMetaBuffer, buf);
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

    std::remove(tmpPath.c_str());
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

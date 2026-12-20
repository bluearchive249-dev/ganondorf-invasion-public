// Copyright (c) 2026 Grimsfrost. All rights reserved. No copying, editing or additions, by people or AI tools, without the author's written consent. See AI-POLICY.md.
// SoH: "Play as Ganondorf", cutscenes with the roles swapped: Link plays the villain's part (z_en_viewer.c draws him in
// Ganondorf's place). Here: what the villain says. Ganondorf's lines become Link's own: no words, just his shouts and
// grunts, in his voice.
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/custom-message/CustomMessageManager.h"
#include "GanondorfText.h"
#include "soh/ShipInit.hpp"
#include <string>

extern "C" {
#include "z64.h"
#include "macros.h"
#include "functions.h"
#include "variables.h"
#include "GanondorfTuning.h"
extern PlayState* gPlayState;
s32 GdfVillain_SpeaksAlone(PlayState* play);
s32 GdfVillain_On(PlayState* play);
s32 GdfVillain_Active(PlayState* play);
}

static const struct {
    const char* text;
    u16 sfx;
} sVillainLines[] = {
    { "Hyah!", NA_SE_VO_LI_SWORD_N },
    { "Hup... %rHYAAAH!%w", NA_SE_VO_LI_SWORD_L },
    { "Hmph!", NA_SE_VO_LI_AUTO_JUMP },
    { "...Hah!", NA_SE_VO_LI_SWORD_N },
    { "Hiyaah!", NA_SE_VO_LI_LASH },
    { "Hngh... %rHAAAH!%w", NA_SE_VO_LI_MAGIC_ATTACK },
    { "Hah... hah...", NA_SE_VO_LI_BREATH_REST },
    { "Hrrgh!", NA_SE_VO_LI_PUSH },
    { "Yaaah!", NA_SE_VO_LI_FALL_S },
    { "Hup! Hah! %rHIYAAAH!%w", NA_SE_VO_LI_SWORD_L },
};

// The villain's own lines, scene by scene: each of Ganondorf's lines given Link's shouts in its place, the boxes' timing
// (the cutscene's) kept, and his voice at each box
struct VillainScripted {
    u16 id;
    const char* text;
    u16 sfx[4];   // at each box
    u8 delay[4];  // (frames to the next box, as the text's own)
};
static const VillainScripted sScripted[] = {
    // The Temple of Time, the giant: "Geh heh heh! Excellent work! ... I owe it all to you, kid!"
    { 0x700A,
      "\x1A" "Heh... heh heh... HAH!\x0C<"
      "\x1A" "Hup...!\x01\x05\x41HYAAAAH!\x05\x40\x0CZ"
      "\x1A" "Hngh... hah!\x01Hah! Hah!\x0CP"
      "\x1A" "\x05\x41HIYAAAAAAH!!\x05\x40\x0E" "2",
      { NA_SE_VO_LI_SWORD_N, NA_SE_VO_LI_SWORD_L, NA_SE_VO_LI_LASH, NA_SE_VO_LI_MAGIC_ATTACK },
      { 60, 90, 80, 0 } },
    // Zelda sealed in the crystal
    { 0x7085, "\x1A" "Hmph... heh heh!\x02", { NA_SE_VO_LI_AUTO_JUMP }, { 0 } },
    { 0x7086, "\x1A" "Hah!\x01\x05\x41HIYAAAH!\x05\x40\x02", { NA_SE_VO_LI_SWORD_L }, { 0 } },
    { 0x7087, "\x1A" "Hngh... hup!\x01Hyah! Hyaaah!\x02", { NA_SE_VO_LI_LASH }, { 0 } },
    { 0x7066, "\x1A" "\x05\x41HAAAAAAH!!\x05\x40\x02", { NA_SE_VO_LI_MAGIC_ATTACK }, { 0 } },
    // The ending, sealed away in the void: "CURSE YOU...ZELDA! CURSE YOU...SAGES!!"
    { 0x70DB, "\x1A" "\x05\x41HRRRAAAAGH...!\x05\x40\x01\x05\x41RAAAAAAAAH!!\x05\x40\x0E" "2\x02",
      { NA_SE_VO_LI_DEMO_DAMAGE }, { 0 } },
    { 0x70DC, "\x1A" "\x05\x41HAAAAAAH...\x05\x40\x08\x0F!\x09\x0E\x1E\x02", { NA_SE_VO_LI_FALL_L }, { 0 } },
    { 0x70DD, "\x1A" "Hngh... hngh...\x01Hah... hah...\x0CP\x1A\x05\x41HIYAAAAAAAH!!\x05\x40\x0EP\x02",
      { NA_SE_VO_LI_GROAN, NA_SE_VO_LI_SWORD_L }, { 80, 0 } },
    { 0x70DE, "\x1A" "Hah... hah... hrrgh...!\x0EP\x02", { NA_SE_VO_LI_BREATH_REST }, { 0 } },
};

static s16 sVoiceT = -1;   // a scripted line's later boxes: their voices, in time
static s32 sVoiceIdx = 0;
static const VillainScripted* sVoiceLine = nullptr;

static void PlayVoice(u16 sfx) {
    if (sfx != 0) {
        Audio_PlaySfxGeneral(sfx, &gSfxDefaultPos, 4, &gSfxDefaultFreqAndVolScale, &gSfxDefaultFreqAndVolScale,
                             &gSfxDefaultReverb);
    }
}

static s32 sVillainLine = 0;

static void OnOpenText(uint16_t* textId, bool* loadFromMessageTable) {
    PlayState* play = gPlayState;

    if ((play == NULL) || (play->csCtx.state == CS_STATE_IDLE) || !GdfVillain_On(play)) {
        return;
    }
    // His own lines, scene by scene
    for (const VillainScripted& v : sScripted) {
        if (v.id != *textId) {
            continue;
        }
        std::string text = v.text;
        if (text.back() != '\x02') {
            text += '\x02';
        }
        CustomMessage msg = CustomMessage(text, TEXTBOX_TYPE_BLACK, TEXTBOX_POS_BOTTOM);
        msg.LoadIntoFont();
        *loadFromMessageTable = false;
        PlayVoice(v.sfx[0]);
        sVoiceLine = &v;
        sVoiceIdx = 0;
        sVoiceT = v.delay[0] ? (s16)(v.delay[0] + 20) : (s16)-1;
        return;
    }
    if (!GdfVillain_SpeaksAlone(play)) {
        return;
    }
    // Any other line in these cutscenes is the villain's (Ganondorf's, now Link's)
    s32 i = sVillainLine++ % ARRAY_COUNT(sVillainLines);
    CustomMessage msg = CustomMessage(GdfFitBoxes(sVillainLines[i].text), TEXTBOX_TYPE_BLACK, TEXTBOX_POS_BOTTOM);

    msg.AutoFormat();
    msg.LoadIntoFont();
    *loadFromMessageTable = false;
    PlayVoice(sVillainLines[i].sfx);
}

static void OnFrame() {
    if ((sVoiceT < 0) || (sVoiceLine == nullptr)) {
        return;
    }
    if (--sVoiceT == 0) {
        sVoiceIdx++;
        if ((sVoiceIdx >= 4) || (sVoiceLine->sfx[sVoiceIdx] == 0)) {
            sVoiceT = -1;
            return;
        }
        PlayVoice(sVoiceLine->sfx[sVoiceIdx]);
        sVoiceT = sVoiceLine->delay[sVoiceIdx] ? (s16)(sVoiceLine->delay[sVoiceIdx] + 20) : (s16)-1;
    }
}

// ---- The drawbridge escape's last shot: the zoom on Ganondorf as Link rides off after Zelda ----
// The cutscene's own last shot was framed for the boy standing in his place, so it zoomed in on Ganondorf's middle.
// In its place (from villain.end_cam_from to the cutscene's end): a camera in front of him, his head and chest in the
// frame, coming in close (from villain.end_cam_far to villain.end_cam_near over villain.end_cam_frames), at the
// height of his eyes, so he looks straight into it.
static s16 sEndCam = 0;
static s16 sEndPrev = CAM_ID_MAIN;

static void EndCamera() {
    PlayState* play = gPlayState;
    if (play == nullptr) {
        return;
    }
    Player* p = GET_PLAYER(play);
    s32 from = (s32)GdfTune("villain.end_cam_from", 2130.0f);
    bool want = (p != nullptr) && GdfVillain_Active(play) && (gSaveContext.sceneLayer == 5) &&
                (play->csCtx.state != CS_STATE_IDLE) && (GdfTune("villain.end_cam", 1.0f) != 0.0f) &&
                ((s32)play->csCtx.frames >= from);
    if (want) {
        if (sEndCam == 0) {
            sEndCam = Play_CreateSubCamera(play);
            if (sEndCam == 0) {
                return;
            }
            sEndPrev = play->activeCamera;
            if ((sEndPrev < 0) || (sEndPrev >= NUM_CAMS) || (play->cameraPtrs[sEndPrev] == nullptr)) {
                sEndPrev = CAM_ID_MAIN;
            }
            Play_ChangeCameraStatus(play, sEndPrev, CAM_STAT_WAIT);
            Play_ChangeCameraStatus(play, sEndCam, CAM_STAT_ACTIVE);
        }
        // (still the one showing: the cutscene's own camera can be made the active one again by its next shot)
        if (play->activeCamera != sEndCam) {
            s16 cur = play->activeCamera;
            if ((cur >= 0) && (cur < NUM_CAMS) && (play->cameraPtrs[cur] != nullptr)) {
                sEndPrev = cur;
                Play_ChangeCameraStatus(play, cur, CAM_STAT_WAIT);
            }
            Play_ChangeCameraStatus(play, sEndCam, CAM_STAT_ACTIVE);
        }
        // his head (from his last draw), or where it would be
        Vec3f head = p->bodyPartsPos[PLAYER_BODYPART_HEAD];
        if ((head.y < p->actor.world.pos.y + 40.0f) || (head.y > p->actor.world.pos.y + 400.0f)) {
            head = p->actor.world.pos;
            head.y += GdfTune("villain.end_cam_head", 175.0f);
        }
        f32 t = CLAMP((f32)((s32)play->csCtx.frames - from) / MAX(GdfTune("villain.end_cam_frames", 160.0f), 1.0f), 0.0f,
                      1.0f);
        t = t * t * (3.0f - 2.0f * t);
        f32 dist = GdfTune("villain.end_cam_far", 320.0f) +
                   (GdfTune("villain.end_cam_near", 120.0f) - GdfTune("villain.end_cam_far", 320.0f)) * t;
        s16 yaw = p->actor.shape.rot.y;
        // (looking at the middle of his head and chest, from in front of his eyes)
        Vec3f at = head;
        at.y -= GdfTune("villain.end_cam_down", 30.0f);
        Vec3f eye = { head.x + Math_SinS(yaw) * dist, head.y + GdfTune("villain.end_cam_up", 0.0f),
                      head.z + Math_CosS(yaw) * dist };
        Play_CameraSetAtEye(play, sEndCam, &at, &eye);
        Play_CameraSetFov(play, sEndCam, GdfTune("villain.end_cam_fov", 45.0f));
    } else if (sEndCam != 0) {
        s16 back = ((sEndPrev >= 0) && (sEndPrev < NUM_CAMS) && (play->cameraPtrs[sEndPrev] != nullptr)) ? sEndPrev
                                                                                                       : CAM_ID_MAIN;
        Play_ChangeCameraStatus(play, back, CAM_STAT_ACTIVE);
        Play_ClearCamera(play, sEndCam);
        sEndCam = 0;
    }
}

extern "C" s32 GdfVillain_OwnCamera(s16 camId) {
    return (sEndCam != 0) && (camId == sEndCam);
}

extern "C" s32 GdfVillain_HoldsCamera(void) {
    return sEndCam != 0;
}

static void OnSceneInit(int16_t) {
    sEndCam = 0; // (gone with the last area's cameras)
    sVillainLine = 0;
    sVoiceT = -1;
    sVoiceLine = nullptr;
}

static void RegisterVillainLink() {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnOpenText>(OnOpenText);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSceneInit>(OnSceneInit);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameFrameUpdate>(OnFrame);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerUpdate>(EndCamera);
}

static RegisterShipInitFunc initFunc(RegisterVillainLink, {});

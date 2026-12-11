// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/FurCards.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <mutex>
#include <sstream>

namespace game {

using namespace eps;

namespace {

std::mutex gLock;
std::vector<FurCard> gCards;
std::uint64_t gRevision = 1;
int gNextId = 1;

FurCard* Find(int id) {
    for (FurCard& c : gCards)
        if (c.id == id) return &c;
    return nullptr;
}

FurCard Clamped(FurCard c) {
    c.length = std::clamp(c.length, kFurCardMinLength, kFurCardMaxLength);
    c.width = std::clamp(c.width, kFurCardMinWidth, kFurCardMaxWidth);
    c.opacity = std::clamp(c.opacity, 0.1f, 1.0f);
    c.lift = std::clamp(c.lift, 0.0f, 1.0f);
    c.sag = std::clamp(c.sag, 0.0f, 1.0f);
    c.bulge = std::clamp(c.bulge, 0.0f, 1.0f);
    c.variant = std::clamp(c.variant, 0, 8);
    c.curl = std::clamp(c.curl, -1.0f, 1.0f);
    c.wave = std::clamp(c.wave, -1.0f, 1.0f);
    c.twist = std::clamp(c.twist, -1.0f, 1.0f);
    c.flick = std::clamp(c.flick, 0.0f, 1.0f);
    c.taper = std::clamp(c.taper, 0.0f, 1.0f);
    c.style = std::clamp(c.style, 0, 1);
    c.yaw = std::fmod(c.yaw, 360.0f);
    if (c.yaw > 180.0f) c.yaw -= 360.0f;
    if (c.yaw < -180.0f) c.yaw += 360.0f;
    return c;
}

bool OnCentre(const FurCard& c) { return std::fabs(c.position.x) < 0.012f; }

// Copia los valores de una tarjeta a la otra, reflejados.
void CopyMirrored(const FurCard& from, FurCard& to) {
    const FurCard m = MirrorFurCard(from);
    const int id = to.id, twin = to.twin;
    to = m;
    to.id = id;
    to.twin = twin;
}

FurCardEditor gEditor;

struct PickMesh {
    std::vector<Vec3f> positions;
    std::vector<std::uint32_t> indices;
    float scale = 1.0f;
} gPick;

}  // namespace

FurCard MirrorFurCard(const FurCard& card) {
    FurCard m = card;
    m.position.x = -card.position.x;
    m.yaw = card.yaw == 0.0f ? 0.0f : -card.yaw;
    // Lo que gira hacia un lado, al otro (sin -0 en el texto).
    m.curl = card.curl == 0.0f ? 0.0f : -card.curl;
    m.wave = card.wave == 0.0f ? 0.0f : -card.wave;
    m.twist = card.twist == 0.0f ? 0.0f : -card.twist;
    return m;
}

const char* FurCardPresetName(int preset) {
    static const char* const kNames[kFurCardPresets] = {"Mejilla", "Pluma", "Flequillo", "Rizo", "Punta erizada", "Recto"};
    return kNames[((preset % kFurCardPresets) + kFurCardPresets) % kFurCardPresets];
}

void ApplyFurCardPreset(FurCard& card, int preset) {
    struct P { float length, width, lift, sag, bulge, curl, wave, twist, flick, taper; };
    static const P kPresets[kFurCardPresets] = {
        {0.070f, 0.030f, 0.55f, 0.25f, 0.55f, 0.40f, 0.15f, 0.20f, 0.55f, 0.60f},   // mejilla: sale, se curva hacia fuera y la punta se levanta
        {0.090f, 0.036f, 0.35f, 0.45f, 0.50f, 0.20f, 0.35f, 0.10f, 0.20f, 0.45f},   // pluma: larga, en S suave
        {0.060f, 0.032f, 0.20f, 0.60f, 0.45f, -0.15f, 0.10f, 0.00f, 0.10f, 0.40f},  // flequillo: cae pegado
        {0.050f, 0.024f, 0.50f, 0.20f, 0.60f, 0.90f, 0.00f, 0.50f, 0.80f, 0.70f},   // rizo: se enrosca
        {0.045f, 0.022f, 0.90f, 0.05f, 0.40f, 0.00f, 0.00f, 0.00f, 0.30f, 0.80f},   // punta erizada: casi de pie
        {0.060f, 0.030f, 0.45f, 0.35f, 0.50f, 0.00f, 0.00f, 0.00f, 0.00f, 0.50f},   // recto
    };
    const P& p = kPresets[((preset % kFurCardPresets) + kFurCardPresets) % kFurCardPresets];
    card.length = p.length, card.width = p.width, card.lift = p.lift, card.sag = p.sag, card.bulge = p.bulge;
    card.curl = p.curl, card.wave = p.wave, card.twist = p.twist, card.flick = p.flick, card.taper = p.taper;
}

const std::vector<FurCard>& FurCards() { return gCards; }
std::uint64_t FurCardsRevision() { return gRevision; }
const FurCard* FindFurCard(int id) { return Find(id); }

int AddFurCard(FurCard card, bool symmetric) {
    std::lock_guard<std::mutex> lock(gLock);
    card = Clamped(card);
    card.id = gNextId++;
    card.twin = 0;
    if (symmetric && !OnCentre(card)) {
        FurCard twin = MirrorFurCard(card);
        twin.id = gNextId++;
        twin.twin = card.id;
        card.twin = twin.id;
        gCards.push_back(card);
        gCards.push_back(twin);
    } else {
        gCards.push_back(card);
    }
    ++gRevision;
    return card.id;
}

bool EditFurCard(int id, const FurCard& values, bool symmetric) {
    std::lock_guard<std::mutex> lock(gLock);
    FurCard* card = Find(id);
    if (!card) return false;
    const int keepId = card->id, keepTwin = card->twin;
    *card = Clamped(values);
    card->id = keepId;
    card->twin = keepTwin;
    if (symmetric && !OnCentre(*card)) {
        if (FurCard* twin = card->twin ? Find(card->twin) : nullptr) {
            CopyMirrored(*card, *twin);
        } else {
            FurCard fresh = MirrorFurCard(*card);
            fresh.id = gNextId++;
            fresh.twin = keepId;
            card->twin = fresh.id;  // ojo: push_back puede mover el vector
            const int fresh_id = fresh.id;
            gCards.push_back(fresh);
            Find(keepId)->twin = fresh_id;
        }
    }
    ++gRevision;
    return true;
}

bool RemoveFurCard(int id, bool symmetric) {
    std::lock_guard<std::mutex> lock(gLock);
    FurCard* card = Find(id);
    if (!card) return false;
    const int twin = card->twin;
    const auto drop = [&](int which) {
        gCards.erase(std::remove_if(gCards.begin(), gCards.end(), [&](const FurCard& c) { return c.id == which; }), gCards.end());
    };
    drop(id);
    if (symmetric && twin) drop(twin);
    else if (twin)
        if (FurCard* other = Find(twin)) other->twin = 0;
    if (gEditor.selected == id || (symmetric && gEditor.selected == twin)) gEditor.selected = 0;
    ++gRevision;
    return true;
}

void ClearFurCards() {
    std::lock_guard<std::mutex> lock(gLock);
    gCards.clear();
    gEditor.selected = 0;
    ++gRevision;
}

bool SaveFurCards(const std::string& path) {
    std::lock_guard<std::mutex> lock(gLock);
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;
    out << "# Tarjetas de pelo puestas a mano (editor de tarjetas). Una por linea:\n"
           "# id gemela x y z giro largo ancho opacidad separacion caida abombado variante curva ese torsion punta afinado imagen\n"
           "# (en la figura de 1,80 m, en metros; el giro en grados; imagen 0 mechones, 1 detallado)\n";
    char line[320];
    for (const FurCard& c : gCards) {
        std::snprintf(line, sizeof(line), "tarjeta %d %d %.4f %.4f %.4f %.1f %.4f %.4f %.2f %.2f %.2f %.2f %d %.2f %.2f %.2f %.2f %.2f %d\n", c.id, c.twin, c.position.x, c.position.y, c.position.z, c.yaw,
                      c.length, c.width, c.opacity, c.lift, c.sag, c.bulge, c.variant, c.curl, c.wave, c.twist, c.flick, c.taper, c.style);
        out << line;
    }
    return static_cast<bool>(out);
}

bool LoadFurCards(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::vector<FurCard> loaded;
    std::string text;
    int maxId = 0;
    while (std::getline(in, text)) {
        if (text.empty() || text[0] == '#') continue;
        std::istringstream words(text);
        std::string tag;
        FurCard c;
        words >> tag >> c.id >> c.twin >> c.position.x >> c.position.y >> c.position.z >> c.yaw >> c.length >> c.width >> c.opacity >> c.lift >> c.sag >> c.bulge >> c.variant;
        if (tag != "tarjeta" || words.fail() || c.id <= 0) continue;
        // Las formas llegaron despues: si la linea no las trae, la tarjeta queda como era (recta, con la imagen de mechones).
        FurCard shaped = c;
        if (words >> shaped.curl >> shaped.wave >> shaped.twist >> shaped.flick >> shaped.taper >> shaped.style) c = shaped;
        else c.curl = c.wave = c.twist = c.flick = 0.0f, c.taper = 0.5f, c.style = 0;
        const int id = c.id, twin = c.twin;
        c = Clamped(c);
        c.id = id;
        c.twin = twin;
        maxId = std::max(maxId, id);
        loaded.push_back(c);
    }
    std::lock_guard<std::mutex> lock(gLock);
    gCards = std::move(loaded);
    gNextId = maxId + 1;
    gEditor.selected = 0;
    ++gRevision;
    return true;
}

FurCardEditor& FurCardEdit() { return gEditor; }

void SetFurPickMesh(std::vector<Vec3f> positions, std::vector<std::uint32_t> indices, float scale) {
    gPick.positions = std::move(positions);
    gPick.indices = std::move(indices);
    gPick.scale = std::max(scale, 1e-3f);
}

bool PickFurSkin(const Vec3f& origin, const Vec3f& direction, Vec3f& position, Vec3f& normal) {
    float best = std::numeric_limits<float>::max();
    bool found = false;
    for (std::size_t i = 0; i + 2 < gPick.indices.size(); i += 3) {
        const Vec3f& a = gPick.positions[gPick.indices[i]];
        const Vec3f& b = gPick.positions[gPick.indices[i + 1]];
        const Vec3f& c = gPick.positions[gPick.indices[i + 2]];
        // Moller-Trumbore, a doble cara (la piel se apunta de frente, pero las mallas no siempre estan bien orientadas).
        const Vec3f e1 = b - a, e2 = c - a;
        const Vec3f p = Cross(direction, e2);
        const float det = Dot(e1, p);
        if (std::fabs(det) < 1e-12f) continue;
        const float inv = 1.0f / det;
        const Vec3f t = origin - a;
        const float u = Dot(t, p) * inv;
        if (u < 0.0f || u > 1.0f) continue;
        const Vec3f q = Cross(t, e1);
        const float v = Dot(direction, q) * inv;
        if (v < 0.0f || u + v > 1.0f) continue;
        const float d = Dot(e2, q) * inv;
        if (d <= 0.0f || d >= best) continue;
        best = d;
        found = true;
        position = (origin + direction * d) * (1.0f / gPick.scale);
        Vec3f n = Normalize(Cross(e1, e2));
        if (Dot(n, direction) > 0.0f) n = n * -1.0f;  // la cara que mira a quien apunta
        normal = n;
    }
    return found;
}

int PickFurCard(const Vec3f& origin, const Vec3f& direction, float maxDistance) {
    int best = 0;
    float bestDistance = maxDistance * maxDistance;
    for (const FurCard& c : gCards) {
        const Vec3f at = c.position * gPick.scale;
        const Vec3f d = at - origin;
        const float along = Dot(d, direction);
        if (along <= 0.0f) continue;
        const Vec3f off = d - direction * along;
        const float dist2 = Dot(off, off);
        if (dist2 < bestDistance) bestDistance = dist2, best = c.id;
    }
    return best;
}

}  // namespace game

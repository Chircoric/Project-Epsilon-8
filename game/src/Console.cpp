// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Console.cpp - Los comandos de consola del juego y las categorias de quien puede usarlos.
#include "game/Console.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <sstream>

#include "game/Tutorial.h"
#include "game/Units.h"

namespace game {

using namespace eps;
using Kind = TargetRef::Kind;

namespace {

std::string Lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

}  // namespace

const char* Name(Rank rank) {
    switch (rank) {
        case Rank::Player: return "jugador";
        case Rank::Moderator: return "moderador";
        case Rank::Admin: return "administrador";
        case Rank::Owner: return "dueño";
        case Rank::Developer: return "desarrollador";
    }
    return "jugador";
}

bool ParseRank(const std::string& word, Rank& out) {
    const std::string w = Lower(word);
    if (w == "jugador" || w == "player") out = Rank::Player;
    else if (w == "moderador" || w == "mod") out = Rank::Moderator;
    else if (w == "administrador" || w == "admin") out = Rank::Admin;
    else if (w == "dueño" || w == "dueno" || w == "owner") out = Rank::Owner;
    else if (w == "desarrollador" || w == "dev" || w == "developer") out = Rank::Developer;
    else return false;
    return true;
}

Rank RankBook::Of(const std::string& playerId) const {
    const auto it = ranks_.find(playerId);
    return it == ranks_.end() ? Rank::Player : it->second;
}

void RankBook::Set(const std::string& playerId, Rank rank) {
    if (rank == Rank::Player) ranks_.erase(playerId);
    else ranks_[playerId] = rank;
}

bool RankBook::Load(const std::string& path, std::string* error) {
    std::ifstream in(path);
    if (!in) return true;  // sin archivo, nadie tiene categoria
    std::map<std::string, Rank> loaded;
    std::string line;
    int number = 0;
    while (std::getline(in, line)) {
        ++number;
        const std::size_t hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        std::istringstream row(line);
        std::string id, word;
        if (!(row >> id)) continue;
        Rank rank = Rank::Player;
        if (!(row >> word) || !ParseRank(word, rank)) {
            if (error) *error = "linea " + std::to_string(number) + ": categoria desconocida";
            return false;
        }
        if (rank != Rank::Player) loaded[id] = rank;
    }
    ranks_ = std::move(loaded);
    return true;
}

bool RankBook::Save(const std::string& path, std::string* error) const {
    std::ofstream out(path, std::ios::trunc);
    if (!out) {
        if (error) *error = "no se pudo escribir " + path;
        return false;
    }
    out << "# Categorias del personal: <id del jugador> <moderador|administrador|dueño|desarrollador>\n";
    for (const auto& [id, rank] : ranks_) out << id << ' ' << Name(rank) << '\n';
    return static_cast<bool>(out);
}

std::string RunCommand(CommandRegistry& commands, Rank rank, const std::string& line, bool* allowed) {
    if (allowed) *allowed = CanUseCommands(rank);
    if (!CanUseCommands(rank)) return "No tienes permiso para usar comandos: hace falta ser moderador, administrador, dueño o desarrollador.";
    return commands.Execute(line);
}

// Lo que se puede escribir en la consola o pasar con --cmd.
void RegisterGameCommands(CommandRegistry& commands, GameSession& g, TargetRef& target, World* shown) {
    const auto findContact = [&g](const std::string& word) -> std::optional<TargetRef> {
        const World& w = g.GetWorld();
        // Por tipo, lo mas cercano. Asi una prueba no depende de como se llame cada cosa.
        std::optional<TargetRef> best;
        double nearest = 1.0e300;
        const auto consider = [&](const TargetRef& t) {
            const std::optional<TargetInfo> info = g.Resolve(t);
            if (!info) return;
            const double d = Length(info->position - g.Ship().position);
            if (d < nearest) {
                nearest = d;
                best = t;
            }
        };
        const int system = g.NearestSystem();
        const astro::StarSystemData& data = *w.systems[static_cast<std::size_t>(system)];
        if (word == "estrella") for (int m = 0; m < data.StarCount(); ++m) consider({Kind::Star, system, m});
        if (word == "planeta")
            for (std::size_t b = 0; b < data.bodies.size(); ++b)
                if (data.bodies[b].parent < 0 && data.bodies[b].kind != astro::PlanetClass::Comet && data.bodies[b].kind != astro::PlanetClass::Asteroid) consider({Kind::Planet, system, static_cast<int>(b)});
        // Para probar la luz de un mundo con aire: el rocoso con atmosfera mas cercano, o el rocoso mas cercano.
        if (word == "terrestre") {
            for (int pass = 0; pass < 2 && !best; ++pass)
                for (std::size_t b = 0; b < data.bodies.size(); ++b) {
                    const astro::BodyData& body = data.bodies[b];
                    const bool rocky = body.kind == astro::PlanetClass::Terran || body.kind == astro::PlanetClass::Desert || body.kind == astro::PlanetClass::Rock || body.kind == astro::PlanetClass::Mercurial;
                    if (rocky && body.parent < 0 && (pass == 1 || body.materials.pressure > 0.05)) consider({Kind::Planet, system, static_cast<int>(b)});
                }
        }
        if (word == "campo") for (std::size_t b = 0; b < data.belts.size(); ++b) consider({Kind::Belt, system, static_cast<int>(b)});
        if (word == "estacion") for (const Station& s : g.Stations().All()) consider({Kind::Station, s.site.system, s.id});
        for (const Anomaly& a : g.Anomalies()) {
            const bool structure = word == "estructura" && a.kind == AnomalyKind::Derelict;
            const bool hostile = word == "hostil" && a.stance == Stance::Hostile && a.kind == AnomalyKind::AlienShip;
            const bool bastion = word == "bastion" && a.stance == Stance::Hostile && a.kind == AnomalyKind::AlienStation;
            const bool neutral = word == "neutral" && a.stance == Stance::Neutral && a.kind == AnomalyKind::AlienShip;
            const bool haven = word == "refugio" && a.stance == Stance::Neutral && a.kind == AnomalyKind::AlienStation;
            const bool armor = word == "coraza" && IsArmorPlanet(a);
            if (structure || hostile || neutral || (bastion && !IsArmorPlanet(a)) || haven || armor) consider({Kind::Anomaly, a.system, a.id});
        }
        return best;
    };

    commands.Add("objetivo", "fija el objetivo: planeta, campo, estrella, estacion, estructura, hostil, neutral, bastion, refugio", [&, findContact](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) return commands.Fail("Uso: objetivo <tipo>");
        const std::optional<TargetRef> found = findContact(args[0]);
        if (!found) return commands.Fail("No hay ninguno");
        target = *found;
        return "Objetivo: " + g.Resolve(target)->name;
    });
    commands.Add("saltar", "mueve la nave junto a un objetivo, para probar: saltar <tipo> [km]", [&, findContact](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) return commands.Fail("Uso: saltar <tipo> [km]");
        const std::optional<TargetRef> found = findContact(args[0]);
        if (!found) return commands.Fail("No hay ninguno");
        target = *found;
        const std::optional<TargetInfo> info = g.Resolve(target);
        g.JumpTo(target, args.size() >= 2 ? std::atof(args[1].c_str()) : info->arrival);
        return "Junto a " + info->name;
    });
    commands.Add("eclipse", "pone la nave en la sombra del planeta objetivo, de espaldas al sol, para probar: eclipse [km]", [&, findContact](const CommandRegistry::Args& args) -> std::string {
        const std::optional<TargetInfo> planet = g.Resolve(target);
        const std::optional<TargetRef> starRef = findContact("estrella");
        const std::optional<TargetInfo> star = starRef ? g.Resolve(*starRef) : std::nullopt;
        if (!planet || !star) return commands.Fail("Hace falta un planeta como objetivo y una estrella");
        const double km = args.empty() ? planet->arrival : std::atof(args[0].c_str());
        // JumpTo coloca la nave en la direccion en que ya esta: se la pone antes detras del planeta.
        g.Ship().position = planet->position + Normalize(planet->position - star->position) * km;
        g.JumpTo(target, km);
        const Vec3d toStar = star->position - g.Ship().position, toPlanet = planet->position - g.Ship().position;
        char line[160];
        std::snprintf(line, sizeof(line), " (sol a %.3g km, planeta a %.3g km, angulo %.1f grados)", Length(toStar), Length(toPlanet), std::acos(std::clamp(Dot(Normalize(toStar), Normalize(toPlanet)), -1.0, 1.0)) * 180.0 / kPi);
        return "En la sombra de " + planet->name + line;
    });
    commands.Add("diurno", "pone la nave en el lado iluminado del planeta objetivo, con el sol a la espalda, para probar: diurno [km] [grados]", [&, findContact](const CommandRegistry::Args& args) -> std::string {
        const std::optional<TargetInfo> planet = g.Resolve(target);
        const std::optional<TargetRef> starRef = findContact("estrella");
        const std::optional<TargetInfo> star = starRef ? g.Resolve(*starRef) : std::nullopt;
        if (!planet || !star) return commands.Fail("Hace falta un planeta como objetivo y una estrella");
        const double km = args.empty() ? planet->arrival : std::atof(args[0].c_str());
        // Los grados separan la nave de la linea sol-planeta: 0 = fase llena, 90 = media luna.
        const double angle = (args.size() >= 2 ? std::atof(args[1].c_str()) : 0.0) * kPi / 180.0;
        const Vec3d toStar = Normalize(star->position - planet->position);
        Vec3d side = Cross(toStar, Vec3d(0.0, 1.0, 0.0));
        if (Length(side) < 1.0e-6) side = Cross(toStar, Vec3d(1.0, 0.0, 0.0));
        side = Normalize(side);
        g.Ship().position = planet->position + (toStar * std::cos(angle) + side * std::sin(angle)) * km;
        g.JumpTo(target, km);
        return "Lado iluminado de " + planet->name;
    });
    commands.Add("cine", "vista cine: sin interfaz, reticula ni nave, sin mover nada (tecla P): cine [si|no]", [&](const CommandRegistry::Args& args) -> std::string {
        g.cinema = args.empty() ? !g.cinema : (args[0] == "si" || args[0] == "1");
        return g.cinema ? "Vista cine" : "Vista cine apagada";
    });
    commands.Add("foto", "modo foto: sin interfaz, nave ni niebla, junto al planeta o estrella objetivo: foto [radios=2.6, estrella 3.4] [fase en grados=45, solo planetas] [altura sobre el plano de la orbita en grados=0, para ver anillos] | foto no", [&, findContact](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty() && args[0] == "no") {
            g.photo = false;
            return "Modo foto apagado";
        }
        // Con una estrella como objetivo, la foto es de la estrella, vista desde donde esta la nave.
        if (const std::optional<TargetInfo> sun = g.Resolve(target); sun && target.kind == Kind::Star) {
            const double km = sun->radius * (args.empty() ? 3.4 : std::max(std::atof(args[0].c_str()), 1.05));
            g.Ship().position = sun->position + Normalize(g.Ship().position - sun->position) * km;
            g.JumpTo(target, km);
            if (const std::optional<TargetInfo> now = g.Resolve(target)) FaceTo(g.Ship(), now->position - g.Ship().position);
            g.photo = true;
            return "Foto de " + sun->name;
        }
        if (!g.Resolve(target) || target.kind != Kind::Planet) {
            const std::optional<TargetRef> found = findContact("planeta");
            if (!found) return commands.Fail("No hay planeta");
            target = *found;
        }
        const std::optional<TargetInfo> planet = g.Resolve(target);
        const std::optional<TargetRef> starRef = findContact("estrella");
        const std::optional<TargetInfo> star = starRef ? g.Resolve(*starRef) : std::nullopt;
        if (!planet || !star) return commands.Fail("Hace falta un planeta como objetivo y una estrella");
        const double radii = args.empty() ? 2.6 : std::max(std::atof(args[0].c_str()), 1.05);
        const double angle = (args.size() >= 2 ? std::atof(args[1].c_str()) : 45.0) * kPi / 180.0;
        const double km = planet->radius * radii;
        const Vec3d toStar = Normalize(star->position - planet->position);
        Vec3d side = Cross(toStar, Vec3d(0.0, 1.0, 0.0));
        if (Length(side) < 1.0e-6) side = Cross(toStar, Vec3d(1.0, 0.0, 0.0));
        side = Normalize(side);
        // La altura saca la camara del plano de la orbita: de canto, unos anillos son solo una raya.
        const double height = (args.size() >= 3 ? std::atof(args[2].c_str()) : 0.0) * kPi / 180.0;
        const Vec3d up = Normalize(Cross(side, toStar));
        g.Ship().position = planet->position + ((toStar * std::cos(angle) + side * std::sin(angle)) * std::cos(height) + up * std::sin(height)) * km;
        g.JumpTo(target, km);
        if (const std::optional<TargetInfo> now = g.Resolve(target)) FaceTo(g.Ship(), now->position - g.Ship().position);
        g.photo = true;
        return "Foto de " + planet->name;
    });
    // Las ordenes del jugador pasan por GameSession::Apply, como las de la interfaz. Lo que queda
    // llamando a la sesion directamente son trucos de prueba (saltar, regalo, nivel, aparecer...):
    // en red se ejecutaran en el servidor, con el texto del comando.
    using C = CommandType;
    // ---- Flota: varias naves en el mismo mundo (docs/multijugador.md, fase 3a) ----
    commands.Add("nave", "varias naves: nave (lista) | nave nueva [km] | nave ver <id> (pasa a llevarla; tambien F2) | nave <id> <orden...> (cualquier comando, para esa nave)",
                 [&](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) {
            std::string list = "Naves:";
            for (int i = 0; i < g.VesselCount(); ++i) {
                const Vessel& v = g.VesselAt(i);
                char line[160];
                std::snprintf(line, sizeof(line), " %d%s (%s, casco %.0f %%, burbuja %d, sistema %d, dia %.2f)", v.id, i == g.Focus() ? "*" : "", v.phase == GamePhase::Flying ? Name(v.ship.mode) : v.phase == GamePhase::Away ? "ausente" : "perdida",
                              100.0 * v.ship.hull / v.rules.hull, g.BubbleOf(i), v.nearestSystem, g.ClockOf(i) / 86400.0);
                list += line;
            }
            return list;
        }
        if (args[0] == "nueva") {
            // nave nueva [km] [clase 0-9] [variante 0-2]: sin clase, una de serie
            const int id = g.AddVessel(args.size() >= 2 ? std::atof(args[1].c_str()) : 20.0, args.size() >= 3 ? std::atoi(args[2].c_str()) : -1, args.size() >= 4 ? std::atoi(args[3].c_str()) : 0);
            target = TargetRef{Kind::Ship, g.NearestSystem(), id};
            return "Nave " + std::to_string(id) + " a tu costado; es el objetivo";
        }
        const bool look = args[0] == "ver";
        if (look && args.size() < 2) return commands.Fail("Uso: nave ver <id>");
        const int index = g.IndexOfVessel(std::atoi(args[look ? 1 : 0].c_str()));
        if (index < 0) return commands.Fail("No hay ninguna nave con ese numero");
        if (look) {
            g.SetFocus(index);
            target = {};
            return "Llevas la nave " + std::to_string(g.VesselId());
        }
        if (args.size() < 2) return commands.Fail("Uso: nave <id> <orden...>");
        // El resto de la linea es un comando cualquiera, que se ejecuta con esa nave como la del foco.
        std::string line;
        for (std::size_t i = 1; i < args.size(); ++i) line += (i > 1 ? " " : "") + args[i];
        // El objetivo es uno solo para toda la consola: "nave 2 objetivo planeta" y luego "nave 2 ir".
        const int back = g.Focus();
        g.SetFocus(index);
        const std::string answer = commands.Execute(line);
        g.SetFocus(back);
        return "[nave " + args[0] + "] " + answer;
    });
    // ---- Tripulacion: varios jugadores en la misma nave (fase 3b) ----
    const auto seatArg = [](const std::string& w) {
        if (w == "pilotaje" || w == "piloto") return Seat::Pilot;
        if (w == "armas" || w == "tactico") return Seat::Tactical;
        if (w == "ingenieria") return Seat::Engineering;
        return Seat::Count;
    };
    const auto seatsOf = [](const PlayerState& p) {
        std::string list;
        for (int s = 0; s < static_cast<int>(Seat::Count); ++s)
            if ((p.seats & SeatBit(static_cast<Seat>(s))) != 0) list += (list.empty() ? "" : ", ") + std::string(Name(static_cast<Seat>(s)));
        return list.empty() ? std::string("sin puesto") : list;
    };
    commands.Add("jugador", "varios jugadores: jugador (lista) | jugador nuevo [nombre] (entra en tu nave) | jugador ver <n> (pasas a ser el; tambien F3) | jugador <n> <orden...>",
                 [&, seatsOf](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) {
            std::string list = "Jugadores:";
            for (int p = 0; p < g.PlayerCount(); ++p) {
                const PlayerState& player = g.PlayerAt(p);
                list += " " + std::to_string(p + 1) + (p == g.FocusPlayer() ? "*" : "") + " " + player.name + " (nave " + std::to_string(g.VesselAt(player.vessel).id) + ": " + (player.connected ? seatsOf(player) : std::string("desconectado")) + (player.onFoot ? ", a pie" : "") + ")";
            }
            return list;
        }
        if (args[0] == "nuevo") {
            std::string name;
            for (std::size_t i = 1; i < args.size(); ++i) name += (i > 1 ? " " : "") + args[i];
            const int p = g.AddPlayer(name);
            if (p < 0) return commands.Fail("No se pudo");
            return "Jugador " + std::to_string(p + 1) + ", " + g.PlayerAt(p).name + ": " + seatsOf(g.PlayerAt(p));
        }
        const bool look = args[0] == "ver";
        if (look && args.size() < 2) return commands.Fail("Uso: jugador ver <n>");
        const int player = std::atoi(args[look ? 1 : 0].c_str()) - 1;
        if (player < 0 || player >= g.PlayerCount()) return commands.Fail("No hay ningun jugador con ese numero");
        if (look) {
            g.SetFocusPlayer(player);
            return "Eres " + g.PlayerAt(player).name + ": " + seatsOf(g.PlayerAt(player));
        }
        if (args.size() < 2) return commands.Fail("Uso: jugador <n> <orden...>");
        std::string line;
        for (std::size_t i = 1; i < args.size(); ++i) line += (i > 1 ? " " : "") + args[i];
        const int back = g.FocusPlayer();
        g.SetFocusPlayer(player);
        const std::string answer = commands.Execute(line);
        g.SetFocusPlayer(back);
        return "[jugador " + args[0] + "] " + answer;
    });
    commands.Add("puesto", "tus puestos en la nave: puesto (los dice) | puesto <pilotaje|armas|ingenieria> (lo ocupas si esta libre) | puesto dejar <...>",
                 [&, seatArg, seatsOf](const CommandRegistry::Args& args) -> std::string {
        const int me = g.FocusPlayer();
        if (args.empty()) return seatsOf(g.PlayerAt(me));
        const bool leave = args[0] == "dejar";
        if (leave && args.size() < 2) return commands.Fail("Uso: puesto dejar <pilotaje|armas|ingenieria>");
        const Seat seat = seatArg(args[leave ? 1 : 0]);
        if (seat == Seat::Count) return commands.Fail("Los puestos son pilotaje, armas e ingenieria");
        if (leave) return g.LeaveSeat(me, seat) ? "Puesto libre. Te quedan: " + seatsOf(g.PlayerAt(me)) : commands.Fail("Ese puesto no es tuyo");
        if (g.TakeSeat(me, seat)) return "Tuyo. Llevas: " + seatsOf(g.PlayerAt(me));
        const int holder = g.SeatHolder(seat);
        return commands.Fail("Lo lleva " + (holder >= 0 ? g.PlayerAt(holder).name : std::string("otro")));
    });
    // ---- Ficha y mando (docs/diseno-mantenimiento-avatar.md, apartado 3) ----
    commands.Add("ficha", "las cuatro estadisticas: ficha (las dice) | ficha <audacia|tenacidad|firmeza|adaptabilidad|todo> <0-100> | ficha subcapitan <...> <0-100>",
                 [&](const CommandRegistry::Args& args) -> std::string {
        const int me = g.FocusPlayer(), vessel = g.Focus();
        const auto describe = [](const CrewSheet& sheet, const CrewBonus& bonus) {
            std::string line;
            for (int i = 0; i < kCrewStatCount; ++i) {
                const CrewStat stat = static_cast<CrewStat>(i);
                char part[96];
                std::snprintf(part, sizeof(part), "%s%s %.0f (%s +%.1f %%)", i > 0 ? ", " : "", Name(stat), sheet.Get(stat), Effect(stat), bonus[static_cast<std::size_t>(i)] * 100.0);
                line += part;
            }
            return line;
        };
        if (args.empty()) {
            const Subcaptain& officer = g.VesselAt(vessel).subcaptain;
            const CrewSheet& mine = g.PlayerAt(me).sheet;
            return g.PlayerAt(me).name + ": " + describe(mine, AvatarBonus(mine)) + ". Sub capitan " + officer.name + " (" + Name(RankOf(officer.sheet)) + "): " + describe(officer.sheet, SubcaptainBonus(officer.sheet));
        }
        const bool other = args[0] == "subcapitan";
        if (args.size() < (other ? 3u : 2u)) return commands.Fail("Uso: ficha [subcapitan] <estadistica|todo> <0-100>");
        const std::string& word = args[other ? 1 : 0];
        const double points = std::atof(args[other ? 2 : 1].c_str());
        CrewSheet sheet = other ? g.VesselAt(vessel).subcaptain.sheet : g.PlayerAt(me).sheet;
        bool found = false;
        for (int i = 0; i < kCrewStatCount; ++i) {
            const CrewStat stat = static_cast<CrewStat>(i);
            if (word != "todo" && Lower(word) != Lower(Name(stat))) continue;
            sheet.Set(stat, points);
            found = true;
        }
        if (!found) return commands.Fail("Las estadisticas son audacia, tenacidad, firmeza y adaptabilidad (o todo)");
        if (other) g.SetSubcaptainSheet(vessel, sheet);
        else g.SetSheet(me, sheet);
        return describe(sheet, other ? SubcaptainBonus(sheet) : AvatarBonus(sheet));
    });
    commands.Add("capitan", "quien manda la nave: capitan (lo dice) | capitan mio|subcapitan|<n de la lista> (solo el dueno) | capitan aceptar|rechazar",
                 [&](const CommandRegistry::Args& args) -> std::string {
        const auto who = [&] {
            const Vessel& v = g.VesselAt(g.Focus());
            const int commander = g.CommanderOf(g.Focus());
            std::string line = "Manda " + (commander >= 0 ? g.PlayerAt(commander).name : "el sub capitan " + v.subcaptain.name);
            const int owner = g.PlayerById(v.owner), offered = g.PlayerById(v.commandOffer);
            line += ". Dueno: " + (owner >= 0 ? g.PlayerAt(owner).name : v.owner);
            if (offered >= 0) line += ". Ofrecido a " + g.PlayerAt(offered).name;
            const std::vector<int> mates = g.CrewAboard(g.Focus());
            for (std::size_t i = 0; i < mates.size(); ++i) line += (i == 0 ? ". A bordo: " : ", ") + std::to_string(i + 1) + " " + g.PlayerAt(mates[i]).name;
            return line;
        };
        if (args.empty()) return who();
        ShipCommand order = Order(C::GiveCommand, static_cast<int>(CommandHolder::Owner));
        if (args[0] == "aceptar" || args[0] == "rechazar") order = Order(C::AnswerCommand, args[0] == "aceptar" ? 1 : 0);
        else if (args[0] == "subcapitan") order = Order(C::GiveCommand, static_cast<int>(CommandHolder::Subcaptain));
        else if (args[0] != "mio") {
            const int n = std::atoi(args[0].c_str());
            if (n < 1) return commands.Fail("Uso: capitan mio|subcapitan|<n>|aceptar|rechazar");
            order = Order(C::GiveCommand, static_cast<int>(CommandHolder::Player), n - 1);
        }
        const CommandResult result = g.Apply(order);
        if (!result) return commands.Fail(result.why.empty() ? "No se pudo" : result.why);
        return who();
    });
    // ---- Nutricion, descanso y viveres (mismo documento, apartados 4 y 7) ----
    commands.Add("necesidades", "nutricion y descanso: necesidades (las dice) | necesidades <nutricion|descanso|todo> <0-100> | necesidades pasar <minutos jugados>",
                 [&](const CommandRegistry::Args& args) -> std::string {
        const int me = g.FocusPlayer();
        Needs needs = g.PlayerAt(me).needs;
        if (!args.empty() && args.size() < 2) return commands.Fail("Uso: necesidades <nutricion|descanso|todo> <0-100> | necesidades pasar <minutos>");
        if (!args.empty() && args[0] == "pasar") {
            Pass(needs, std::atof(args[1].c_str()) * 60.0, g.Rules().needs);
            g.SetNeeds(me, needs);
        } else if (!args.empty()) {
            const bool all = args[0] == "todo";
            if (!all && args[0] != "nutricion" && args[0] != "descanso") return commands.Fail("Las barras son nutricion y descanso (o todo)");
            for (int i = 0; i < kNeedCount; ++i)
                if (all || (args[0] == "nutricion") == (static_cast<Need>(i) == Need::Nutrition)) needs.Set(static_cast<Need>(i), std::atof(args[1].c_str()));
            g.SetNeeds(me, needs);
        }
        const Condition state = g.ConditionOfPlayer(me);
        char line[160];
        std::snprintf(line, sizeof(line), "Nutricion %.1f, descanso %.1f: %s (%+.1f %% a la nave si mandas)", needs.Get(Need::Nutrition), needs.Get(Need::Rest), Name(state),
                      ConditionBonus(state, g.Mode(), g.Rules().needs) * 100.0);
        return std::string(line);
    });
    commands.Add("viveres", "los de la nave: viveres (los dice) | viveres <meses>", [&](const CommandRegistry::Args& args) -> std::string {
        const SupplyRules& rules = g.Rules().supplies;
        const int vessel = g.Focus();
        if (!args.empty()) g.SetSupplies(vessel, std::atof(args[0].c_str()) * rules.perPersonMonth * rules.shipCrew);
        const double left = g.VesselAt(vessel).supplies;
        char line[120];
        std::snprintf(line, sizeof(line), "Viveres: %s, para %.2f meses de %d personas", MassText(left).c_str(), SupplyMonths(rules, rules.shipCrew, left), rules.shipCrew);
        return std::string(line);
    });
    const auto activity = [&](CommandType type, const CommandRegistry::Args& args, const char* done) -> std::string {
        const CommandResult result = g.Apply(Order(type, !args.empty() && args[0] == "aqui" ? 1 : 0));
        if (!result) return commands.Fail(result.why.empty() ? "No se pudo" : result.why);
        return done;
    };
    commands.Add("comer", "come en la barra del comedor, dentro de la nave (tecla E); comer aqui = desde cualquier punto",
                 [activity](const CommandRegistry::Args& args) { return activity(CommandType::Eat, args, "Comiendo"); });
    commands.Add("dormir", "duerme en la cama de un camarote (tecla E); dormir aqui = desde cualquier punto",
                 [activity](const CommandRegistry::Args& args) { return activity(CommandType::Sleep, args, "Durmiendo"); });
    commands.Add("ir", "piloto automatico al objetivo", [&](const CommandRegistry::Args&) -> std::string { return g.Apply(Order(C::Autopilot, target)) ? "Rumbo fijado" : commands.Fail("Sin objetivo"); });
    commands.Add("drones", "manda los drones mineros al objetivo (planeta o campo)", [&](const CommandRegistry::Args&) -> std::string { return g.Apply(Order(C::DeployDrones, target)) ? "Drones fuera" : commands.Fail("No se pudo"); });
    commands.Add("recoger-drones", "los drones mineros vuelven a sus bahias", [&](const CommandRegistry::Args&) -> std::string {
        g.Apply(Order(C::RecallDrones));
        return "Vuelven";
    });
    commands.Add("extraer", "elemento que extraen los drones (numero atomico; 0 = a granel)", [&](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty()) g.Apply(Order(C::ExtractElement, std::atoi(args[0].c_str())));
        const int z = g.ExtractElement();
        return z > 0 ? std::string(astro::Periodic(z).name) : std::string("A granel");
    });
    commands.Add("elemento", "para probar: suma kg de un elemento al inventario (elemento <z> <kg>)", [&](const CommandRegistry::Args& args) -> std::string {
        if (args.size() < 2) return commands.Fail("Uso: elemento <z> <kg>");
        g.Ship().elements.Add(std::atoi(args[0].c_str()), std::atof(args[1].c_str()));
        return "Hecho";
    });
    commands.Add("estacion", "suelta la estacion origami donde esta la nave", [&](const CommandRegistry::Args&) -> std::string { return g.Apply(Order(C::DeployShipyard)) ? "Estacion soltada" : commands.Fail("No se pudo"); });
    commands.Add("principal", "la origami fabrica una estacion principal en la estrella objetivo", [&](const CommandRegistry::Args&) -> std::string { return g.Apply(Order(C::DeployPower, target)) ? "Fabricada" : commands.Fail("No se pudo"); });
    commands.Add("central", "ahora se llama principal: la origami fabrica una estacion principal", [&](const CommandRegistry::Args&) -> std::string { return g.Apply(Order(C::DeployPower, target)) ? "Fabricada" : commands.Fail("No se pudo"); });
    commands.Add("usar", "recoge de una estacion, entrega material a la origami o explora",[&](const CommandRegistry::Args&) -> std::string { return g.Apply(Order(C::Interact, target)) ? "Hecho" : commands.Fail("No se pudo"); });
    commands.Add("motor", "motor impulso|crucero|hibrida|hiper", [&](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) return commands.Fail("Uso: motor <modo>");
        const DriveMode mode = args[0] == "hiper" ? DriveMode::Hyper : args[0] == "hibrida" ? DriveMode::Warp : args[0] == "crucero" ? DriveMode::Cruise : DriveMode::Impulse;
        return g.Apply(Order(C::SetDrive, static_cast<int>(mode))) ? std::string(Name(mode)) : commands.Fail("No disponible");
    });
    commands.Add("analisis", "abre el analisis del objetivo", [&](const CommandRegistry::Args&) -> std::string {
        g.Apply(Order(C::AnalysisUsed));
        return "Hecho";
    });
    commands.Add("mando", "mando -100..100", [&](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) return commands.Fail("Uso: mando <porcentaje>");
        ShipCommand order = Order(C::SetThrottle);
        order.amount = std::atof(args[0].c_str()) / 100.0;
        g.Apply(order);
        return args[0];
    });
    commands.Add("frenar", "como pulsar Espacio: mando a cero y la nave quieta", [&](const CommandRegistry::Args&) -> std::string {
        g.Apply(Order(C::HoldPosition));
        return "Frenando";
    });
    commands.Add("tiempo", "segundos simulados por segundo real", [&](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty()) g.TimeScale() = std::atof(args[0].c_str());
        return std::to_string(g.TimeScale());
    });
    commands.Add("regalo", "emisores de energia negativa y recursos, para probar: regalo <emisores>", [&](const CommandRegistry::Args& args) -> std::string {
        g.Ship().emitters += args.empty() ? 2 : std::max(std::atoi(args[0].c_str()), 0);
        g.Ship().cargo.Add(Resource::Metal, 2000.0);
        g.Ship().cargo.Add(Resource::Silicate, 800.0);
        return "Hecho";
    });
    commands.Add("blindaje", "fija el blindaje, para probar", [&](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty()) g.Ship().heatShieldTier = std::atoi(args[0].c_str());
        return std::to_string(g.Ship().heatShieldTier);
    });
    commands.Add("maniobra", "fija el nivel de maniobra, para probar", [&](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty()) g.Ship().handlingTier = std::atoi(args[0].c_str());
        return std::to_string(g.Ship().handlingTier);
    });
    commands.Add("escaner", "lanza un barrido; con un numero, fija su nivel", [&](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty()) {
            g.Ship().scannerTier = std::atoi(args[0].c_str());
            return std::to_string(g.Ship().scannerTier);
        }
        return g.Apply(Order(C::StartScan)) ? "Barrido" : commands.Fail("No se pudo");
    });
    commands.Add("casco", "fija el casco, para probar", [&](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty()) g.Ship().hull = std::atof(args[0].c_str());
        return "Hecho";
    });
    commands.Add("revelar", "analiza todo el sistema actual, para probar", [&](const CommandRegistry::Args&) -> std::string {
        g.MarkScanned(g.NearestSystem());
        return "Hecho";
    });
    commands.Add("sondeo", "para probar: distancia en UA a las anomalias frias de este sistema y alcance del escaner", [&](const CommandRegistry::Args&) -> std::string {
        const World& w = g.GetWorld();
        const int system = g.NearestSystem();
        const Vec3d center = w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(system)]);
        char line[256];
        std::snprintf(line, sizeof(line), "Sistema %d: radio %.2f UA, nave a %.2f UA del centro, alcance %.2f UA", system, w.extents[static_cast<std::size_t>(system)] / astro::kAstronomicalUnit,
                      Length(g.Ship().position - center) / astro::kAstronomicalUnit, g.ScanRange() / astro::kAstronomicalUnit);
        std::string out = line;
        for (const Anomaly& a : g.Anomalies()) {
            if (a.system != system || !a.cold) continue;
            const Vec3d p = g.AnomalyPosition(a);
            std::snprintf(line, sizeof(line), "\n  %s: a %.2f UA de la nave, %.2f UA del centro, firma %d, %s", a.name.c_str(), Length(p - g.Ship().position) / astro::kAstronomicalUnit, Length(p - center) / astro::kAstronomicalUnit,
                          a.signature, a.revealed ? "revelada" : "oculta");
            out += line;
        }
        std::snprintf(line, sizeof(line), "\n  Eco hasta %.2f UA%s", g.EchoRange() / astro::kAstronomicalUnit, g.EchoGuaranteed() ? " (tutorial: pista exacta garantizada)" : "");
        out += line;
        if (const std::optional<Vec3d> echo = g.EchoPosition()) {
            const EchoHint& e = g.Echo();
            std::snprintf(line, sizeof(line), "\n  Pista: %.2f UA, rumbo %.0f, elevacion %.0f, error %.2f UA%s, el punto queda a %.2f UA", e.distance / astro::kAstronomicalUnit, e.bearing, e.elevation,
                          e.error / astro::kAstronomicalUnit, e.exact ? " (exacta)" : "", Length(*echo - g.Ship().position) / astro::kAstronomicalUnit);
            out += line;
        }
        if (g.Echo().weak > 0) out += "\n  Senal debil mas alla del alcance: nivel " + std::to_string(g.Echo().needTier);
        return out;
    });
    commands.Add("siluetas", "para probar: las siluetas al alcance (radar manual), con su distancia, nitidez y firma", [&](const CommandRegistry::Args&) -> std::string {
        const std::vector<Silhouette> shapes = g.Silhouettes();
        char line[200];
        if (shapes.empty()) {
            std::snprintf(line, sizeof(line), "Ninguna silueta al alcance (%.2f UA)", g.ScanRange() / astro::kAstronomicalUnit);
            return line;
        }
        std::string out;
        for (const Silhouette& k : shapes) {
            std::snprintf(line, sizeof(line), "%sAnomalia %d: a %.2f UA, nitidez %.0f %%%s", out.empty() ? "" : "\n", k.id, k.distance / astro::kAstronomicalUnit, k.clarity * 100.0,
                          k.weak ? (", debil: pide nivel " + std::to_string(k.needTier)).c_str() : "");
            out += line;
        }
        return out;
    });
    commands.Add("enfocar", "radar manual: enfoca una silueta como el clic encima: enfocar [id] (sin id, la mas cercana; enfocar -1 cancela)", [&](const CommandRegistry::Args& args) -> std::string {
        int id = -1;
        if (!args.empty()) {
            id = std::atoi(args[0].c_str());
        } else {
            double best = 1.0e300;
            for (const Silhouette& k : g.Silhouettes())
                if (!k.weak && k.distance < best) best = k.distance, id = k.id;
            if (id < 0) return commands.Fail("Ninguna silueta enfocable al alcance");
        }
        return g.Apply(Order(C::FocusSilhouette, id)) ? (id < 0 ? "Enfoque cancelado" : "Enfocando la anomalia " + std::to_string(id)) : commands.Fail("No se pudo");
    });
    // ---- Modo creativo ----
    commands.Add("creativo", "modo creativo: invulnerable, todo sin fin, todos los motores y sistemas: creativo [si|no]", [&](const CommandRegistry::Args& args) -> std::string {
        const bool on = args.empty() ? !g.Creative() : (args[0] == "si" || args[0] == "1");
        g.SetCreative(on);
        return on ? "Creativo activado. Prueba: aparecer, viajar, emisores, nivel, tiempo" : "Creativo desactivado";
    });
    // ---- Apartamento del jugador ----
    commands.Add("apartamento", "luz y persiana de tu apartamento (su ventanal se ve desde fuera): apartamento [luz si|no] [persiana abierta|cerrada]", [&](const CommandRegistry::Args& args) -> std::string {
        const int p = g.FocusPlayer();
        bool light = g.PlayerAt(p).apartmentLight, open = g.PlayerAt(p).apartmentBlindOpen;
        for (std::size_t i = 0; i + 1 < args.size(); i += 2) {
            if (args[i] == "luz") light = args[i + 1] == "si" || args[i + 1] == "1";
            else if (args[i] == "persiana") open = args[i + 1] == "abierta" || args[i + 1] == "1";
            else return commands.Fail("Uso: apartamento [luz si|no] [persiana abierta|cerrada]");
        }
        g.SetApartment(p, light, open);
        return std::string("Apartamento: luz ") + (light ? "encendida" : "apagada") + ", persiana " + (open ? "abierta" : "cerrada");
    });
    commands.Add("puertas_acero", "fuerza cerradas las puertas de acero de los ventanales del anillo (en combate se cierran solas): puertas_acero [si|no]", [&](const CommandRegistry::Args& args) -> std::string {
        const bool on = args.empty() || args[0] == "si" || args[0] == "1";
        g.SetShutterTest(on);
        return on ? "Blindaje de ventanales cerrado" : "Blindaje de ventanales: solo en combate";
    });
    commands.Add("cinematica","modo cinematica: la camara sigue cada impacto en el blanco, con tiempo lento (tecla N): cinematica [si|no]", [&](const CommandRegistry::Args& args) -> std::string {
        const bool on = args.empty() ? !g.Cinematic() : (args[0] == "si" || args[0] == "1");
        g.Apply(Order(C::Cinematic, on ? 1 : 0));
        return on ? "Cinematica activada" : "Cinematica desactivada";
    });
    commands.Add("aparecer", "crea delante de la nave: aparecer <hostil|neutral|bastion|bastion1..5|estacion|estructura|capital|coraza> [km] [cantidad]", [&](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) return commands.Fail("Uso: aparecer <hostil|neutral|bastion|bastion1..5|estacion|estructura|capital|coraza> [km] [cantidad]");
        const std::string& what = args[0];
        AnomalyKind kind = AnomalyKind::AlienShip;
        Stance stance = Stance::Hostile;
        int level = 0, shipClass = -1;
        if (what == "neutral") stance = Stance::Neutral;
        else if (what == "bastion") kind = AnomalyKind::AlienStation;
        else if (what.size() == 8 && what.rfind("bastion", 0) == 0 && what[7] >= '1' && what[7] <= '5') {
            kind = AnomalyKind::AlienStation;
            level = what[7] - '0';
        } else if (what == "coraza") {
            kind = AnomalyKind::AlienStation;
            level = kArmorPlanetLevel;
        } else if (what == "capital") shipClass = static_cast<int>(ShipClassId::SupremeCapital);
        else if (what == "estacion") { kind = AnomalyKind::AlienStation; stance = Stance::Neutral; }
        else if (what == "estructura") kind = AnomalyKind::Derelict;
        else if (what != "hostil") return commands.Fail("No conozco eso");
        const double km = args.size() >= 2 ? std::atof(args[1].c_str()) : 2000.0;
        const int count = args.size() >= 3 ? std::clamp(std::atoi(args[2].c_str()), 1, 20) : 1;
        int id = -1;
        for (int i = 0; i < count; ++i) id = g.SpawnAnomaly(kind, stance, km * (1.0 + 0.15 * i), level, shipClass);
        if (id < 0) return commands.Fail("No se pudo");
        target = TargetRef{Kind::Anomaly, g.NearestSystem(), id};
        return std::to_string(count) + " creado(s); el ultimo es el objetivo";
    });
    commands.Add("alerta", "alerta de la especie en el sistema actual (o en otro: alerta <sistema>), y si hay rendicion", [&](const CommandRegistry::Args& args) -> std::string {
        const int system = args.empty() ? g.NearestSystem() : std::atoi(args[0].c_str());
        char line[160];
        std::snprintf(line, sizeof(line), "Sistema %d (region %d): alerta %.0f %%%s, revanchas %d", system, AlertRegion(system, g.Rules().alert), 100.0 * g.SystemAlert(system),
                      g.Surrender() ? ", flota rendida" : "", g.Species().revenges);
        return line;
    });
    commands.Add("viajar", "lleva la nave a la estrella de otro sistema: viajar <sistema>", [&](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) return commands.Fail("Uso: viajar <sistema>");
        const int system = std::atoi(args[0].c_str());
        if (system < 0 || static_cast<std::size_t>(system) >= g.GetWorld().systems.size()) return commands.Fail("No existe");
        g.MarkKnown(system);
        const TargetRef star{Kind::Star, system, 0};
        const std::optional<TargetInfo> info = g.Resolve(star);
        if (!info || !g.JumpTo(star, info->arrival)) return commands.Fail("No se pudo");
        target = star;
        return "En " + g.SystemName(system);
    });
    commands.Add("buscar", "lleva la nave junto al primer astro de una clase, variante o familia de suelo: buscar <terrestre|hielo|lava|roca|mercurio|desierto|gaseoso|helado|caliente|luna | variante (variante lista) | basalto|ferroso|silicato|carbonaceo|oxido|azufrado | hielo-pluton|hielo-europa|hielo-sucio | anillos[-hielo|-estrechos|-polvo]> [n]", [&](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) return commands.Fail("Uso: buscar <clase|variante|familia> [n]");
        using PC = astro::PlanetClass;
        const struct { const char* word; PC kind; } classes[] = {{"terrestre", PC::Terran}, {"hielo", PC::Ice}, {"lava", PC::Lava}, {"roca", PC::Rock}, {"mercurio", PC::Mercurial}, {"desierto", PC::Desert},
                                                                 {"gaseoso", PC::GasGiant}, {"helado", PC::IceGiant}, {"caliente", PC::HotJupiter}, {"luna", PC::Moon}};
        const World& w = g.GetWorld();
        // Lo que se busca: una clase, una variante de aspecto o la familia de suelo dominante de un solido.
        std::function<bool(int, const astro::BodyData&, int)> wanted;
        const auto* chosen = std::find_if(std::begin(classes), std::end(classes), [&](const auto& c) { return args[0] == c.word; });
        const std::optional<astro::PlanetVariant> variant = astro::VariantByKey(args[0]);
        int family = -1;
        for (int f = 0; f < static_cast<int>(astro::SolidFamily::Count); ++f)
            if (args[0] == astro::FamilyName(static_cast<astro::SolidFamily>(f))) family = f;
        if (chosen != std::end(classes)) wanted = [kind = chosen->kind](int, const astro::BodyData& body, int) { return body.kind == kind; };
        else if (variant && *variant != astro::PlanetVariant::None) wanted = [&w, v = *variant](int s, const astro::BodyData&, int b) { return VariantOf(w, s, b) == v; };
        else if (family >= 0) wanted = [family](int, const astro::BodyData& body, int) {
            const bool solid = (body.kind == PC::Rock || body.kind == PC::Desert || body.kind == PC::Moon || body.kind == PC::Ice) && body.materials.iceCap < 0.8;  // bajo el hielo no se ve
            return solid && static_cast<int>(astro::DominantFamily(body.materials)) == family;
        };
        else if (args[0] == "hielo-pluton" || args[0] == "hielo-europa" || args[0] == "hielo-sucio") {
            // Mundos de hielo sin variante, por el estilo que les da su composicion (IceStyleOf).
            const float style = args[0] == "hielo-pluton" ? 1.0f : args[0] == "hielo-europa" ? 2.0f : 3.0f;
            wanted = [&w, style](int s, const astro::BodyData& body, int b) {
                return VariantOf(w, s, b) == astro::PlanetVariant::None && (body.kind == PC::Ice || body.kind == PC::Moon) && astro::IceStyleOf(body.materials) == style;
            };
        }
        else if (args[0].rfind("anillos", 0) == 0) {
            // anillos (cualquiera), anillos-hielo, anillos-estrechos o anillos-polvo.
            int style = -1;
            if (args[0] == "anillos-hielo") style = static_cast<int>(astro::RingStyle::Icy);
            else if (args[0] == "anillos-estrechos") style = static_cast<int>(astro::RingStyle::Narrow);
            else if (args[0] == "anillos-polvo") style = static_cast<int>(astro::RingStyle::Dusty);
            else if (args[0] != "anillos") return commands.Fail("Anillos: anillos, anillos-hielo, anillos-estrechos o anillos-polvo");
            wanted = [&w, style](int s, const astro::BodyData&, int b) {
                const astro::RingInfo ring = RingsOf(w, s, b);
                return ring.Present() && (style < 0 || static_cast<int>(ring.style) == style);
            };
        }
        else return commands.Fail("No conozco esa clase, variante ni familia");
        int skip = args.size() >= 2 ? std::max(std::atoi(args[1].c_str()) - 1, 0) : 0;
        for (std::size_t s = 0; s < w.systems.size(); ++s) {
            const astro::StarSystemData& data = *w.systems[s];
            for (std::size_t b = 0; b < data.bodies.size(); ++b) {
                if (!wanted(static_cast<int>(s), data.bodies[b], static_cast<int>(b)) || data.bodies[b].destroyed || skip-- > 0) continue;
                const int system = static_cast<int>(s);
                g.MarkKnown(system);
                const TargetRef star{Kind::Star, system, 0};
                if (const std::optional<TargetInfo> info = g.Resolve(star)) g.JumpTo(star, info->arrival);
                const TargetRef planet{Kind::Planet, system, static_cast<int>(b)};
                for (int i = 0; i < 60 && !g.Resolve(planet); ++i) g.Step(1.0 / 60.0, {});  // que se cargue el sistema
                const std::optional<TargetInfo> info = g.Resolve(planet);
                if (!info) return commands.Fail("No se pudo cargar");
                g.JumpTo(planet, info->radius * 2.2);
                if (const std::optional<TargetInfo> now = g.Resolve(planet)) FaceTo(g.Ship(), now->position - g.Ship().position);
                target = planet;
                return "Junto a " + info->name + " (sistema " + std::to_string(system) + ", astro " + std::to_string(b) + ")";
            }
        }
        return commands.Fail("No hay ninguno");
    });
    commands.Add("variante", "variante de aspecto del astro objetivo, para capturas: variante (la suya y sus pesos) | variante lista | variante <nombre|ninguna> (la impone)", [&, shown](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty() && args[0] == "lista") {
            std::string text = "ninguna";
            for (const astro::VariantInfo& v : astro::Variants()) text += std::string(", ") + v.key;
            return text;
        }
        const World& w = g.GetWorld();
        if (target.kind != Kind::Planet || target.system < 0 || static_cast<std::size_t>(target.system) >= w.systems.size() || !w.systems[static_cast<std::size_t>(target.system)])
            return commands.Fail("El objetivo no es un planeta");
        const astro::StarSystemData& data = *w.systems[static_cast<std::size_t>(target.system)];
        if (target.index < 0 || static_cast<std::size_t>(target.index) >= data.bodies.size()) return commands.Fail("El objetivo no es un planeta");
        std::string pending;
        if (!args.empty()) {
            const std::optional<astro::PlanetVariant> v = astro::VariantByKey(args[0]);
            if (!v) return commands.Fail("No conozco esa variante (variante lista)");
            int changed = ForceVariant(g.GetWorld(), target.system, target.index, *v);
            if (shown && shown != &g.GetWorld()) changed = ForceVariant(*shown, target.system, target.index, *v);
            if (changed <= 0) pending = " (se vera al cargar el sistema)";
        }
        const astro::BodyData& body = data.bodies[static_cast<std::size_t>(target.index)];
        const astro::VariantInfo* info = astro::InfoOf(VariantOf(w, target.system, target.index));
        const astro::SolidWeights sw = astro::SolidWeightsOf(body.materials);
        char weights[160];
        std::snprintf(weights, sizeof(weights), "; suelo %s (Fe %.2f, Si %.2f, C %.2f, oxido %.2f, S %.2f)", astro::FamilyName(astro::DominantFamily(body.materials)), sw.iron, sw.silicate, sw.carbon, sw.oxide, sw.sulfur);
        return std::string("Variante: ") + (info ? info->name : "ninguna") + pending + weights;
    });
    // Ajustes en vivo de las variantes (PlanetColor.h): colores, azar, laminar, anillos y parametros de forma.
    commands.Add("ajuste", "afina las variantes sin compilar: ajuste (lista) | ajuste <variante> (sus valores) | ajuste <variante> <parametro> <valores> | ajuste guardar | ajuste recargar | ajuste original", [&, shown](const CommandRegistry::Args& args) -> std::string {
        // Los colores y el azar estan en cada superficie: hay que rehacerlas, en la partida y en lo que se dibuja.
        const auto refresh = [&] {
            int changed = RefreshVariantLooks(g.GetWorld());
            if (shown && shown != &g.GetWorld()) changed = RefreshVariantLooks(*shown);
            return changed;
        };
        const std::string& path = astro::VariantTuningPath();
        if (args.empty()) {
            std::string text = "Variantes (ajuste <variante> para ver sus valores):";
            for (const astro::VariantInfo& v : astro::Variants())
                text += std::string("\n  ") + v.key + (astro::ShapeParamsOf(v.effect).empty() ? "" : "  (con forma)");
            return text + "\nArchivo: " + (path.empty() ? std::string("ninguno") : path);
        }
        if (args[0] == "guardar") {
            if (path.empty()) return commands.Fail("No hay archivo de ajustes");
            std::string error;
            if (!astro::SaveVariantTuning(path, &error)) return commands.Fail(error);
            return "Guardado en " + path;
        }
        if (args[0] == "recargar") {
            std::string error;
            const bool ok = astro::LoadVariantTuning(path, &error);
            const int changed = refresh();
            return (ok ? std::string("Recargado ") : "Recargado con errores:\n" + error) + path + " (" + std::to_string(changed) + " astros)";
        }
        if (args[0] == "original") {
            astro::ResetVariantTuning();
            refresh();
            return "Ajustes de la tabla del codigo (el archivo no cambia hasta ajuste guardar)";
        }
        if (args.size() == 1) return astro::DescribeVariant(args[0]);
        const std::vector<std::string> values(args.begin() + 2, args.end());
        std::string error;
        if (!astro::SetVariantValue(args[0], args[1], values, &error)) return commands.Fail(error);
        refresh();
        std::string echo = args[0] + " " + args[1];
        for (const std::string& v : values) echo += " " + v;
        return echo + " (ajuste guardar para conservarlo)";
    });
    commands.Add("emisores","fija los emisores de energia negativa: emisores <n>", [&](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty()) g.Ship().emitters = std::max(std::atoi(args[0].c_str()), 0);
        return std::to_string(g.Ship().emitters);
    });
    commands.Add("nivel", "fija un nivel: nivel <escaner|blindaje|maniobra|computador|armas|enlace|arena|plasma|em|conos|amor|agua|hielo|nitrogeno|radiadores> <n>", [&](const CommandRegistry::Args& args) -> std::string {
        if (args.size() < 2) return commands.Fail("Uso: nivel <escaner|blindaje|maniobra|computador|armas|enlace|arena|plasma|em|conos|amor|agua|hielo|nitrogeno|radiadores> <n>");
        const int n = std::max(std::atoi(args[1].c_str()), 0);
        ShipState& s = g.Ship();
        const std::string& w = args[0];
        const struct { const char* word; int shield; int coolant; } parts[] = {
            {"arena", 0, -1}, {"plasma", 1, -1}, {"em", 2, -1}, {"conos", 3, -1}, {"amor", 4, -1},
            {"agua", -1, 0}, {"hielo", -1, 1}, {"nitrogeno", -1, 2}, {"radiadores", -1, 3}};
        for (const auto& p : parts) {
            if (w != p.word) continue;
            const int tier = std::clamp(n, 0, g.Rules().combat.maxTier);
            if (p.shield >= 0) {
                s.defense.shieldTier[static_cast<std::size_t>(p.shield)] = tier;
                s.defense.charge[static_cast<std::size_t>(p.shield)] = ShieldCapacity(g.Rules().defense, static_cast<ShieldKind>(p.shield), tier);
            } else {
                s.defense.coolantTier[static_cast<std::size_t>(p.coolant)] = tier;
            }
            return "Hecho";
        }
        if (args[0] == "escaner") s.scannerTier = n;
        else if (args[0] == "blindaje") s.heatShieldTier = n;
        else if (args[0] == "maniobra") s.handlingTier = n;
        else if (args[0] == "computador") s.computerTier = std::clamp(n, 1, g.Rules().combat.maxTier);
        else if (args[0] == "armas") for (WeaponMount& m : s.weapons) m.tier = std::clamp(n, 1, g.Rules().combat.maxTier);
        else if (args[0] == "enlace") s.relayTier = n;
        else return commands.Fail("No conozco ese nivel");
        return "Hecho";
    });
    // ---- Escudos y calor ----
    const auto shieldArg = [](const std::string& w, ShieldKind& kind) {
        if (w == "arena") kind = ShieldKind::Dust;
        else if (w == "plasma") kind = ShieldKind::Plasma;
        else if (w == "em" || w == "electromagnetico") kind = ShieldKind::EM;
        else if (w == "conos" || w == "ablativos") kind = ShieldKind::Ablative;
        else if (w == "amor") kind = ShieldKind::Love;
        else return false;
        return true;
    };
    const auto coolantArg = [](const std::string& w, CoolantKind& kind) {
        if (w == "agua") kind = CoolantKind::Water;
        else if (w == "hielo") kind = CoolantKind::Ice;
        else if (w == "nitrogeno") kind = CoolantKind::Nitrogen;
        else if (w == "radiadores") kind = CoolantKind::Radiator;
        else return false;
        return true;
    };
    commands.Add("escudo", "elige el campo: escudo <arena|plasma|em|amor|no>; sin argumento, el siguiente (como K)", [&, shieldArg](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) return Name(static_cast<ShieldKind>(g.Apply(Order(C::CycleShield)).count));
        if (args[0] == "no") {
            g.Apply(Order(C::ShieldOn, 0));
            return "Apagado";
        }
        ShieldKind kind = ShieldKind::Dust;
        if (!shieldArg(args[0], kind)) return commands.Fail("Uso: escudo <arena|plasma|em|amor|no>");
        return g.Apply(Order(C::SetShield, static_cast<int>(kind))) ? std::string(Name(kind)) : commands.Fail("No lo tienes o no es un campo");
    });
    commands.Add("calor", "muestra el calor; con un numero, lo fija (100 es el limite)", [&](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty()) g.Ship().defense.heat = std::clamp(std::atof(args[0].c_str()), 0.0, g.Rules().thermal.maximum);
        return std::to_string(static_cast<int>(g.Ship().defense.heat));
    });
    commands.Add("refrigerante", "enciende o apaga uno: refrigerante <agua|hielo|nitrogeno|radiadores> <si|no>", [&, coolantArg](const CommandRegistry::Args& args) -> std::string {
        CoolantKind kind = CoolantKind::Water;
        if (args.size() < 2 || !coolantArg(args[0], kind)) return commands.Fail("Uso: refrigerante <agua|hielo|nitrogeno|radiadores> <si|no>");
        g.Apply(Order(C::Coolant, static_cast<int>(kind), args[1] == "si" || args[1] == "1" ? 1 : 0));
        return "Hecho";
    });
    commands.Add("destruir", "destruye la anomalia objetivo, para probar", [&](const CommandRegistry::Args&) -> std::string {
        for (Anomaly& a : g.Anomalies())
            if (target.kind == Kind::Anomaly && a.id == target.index && a.maxHull > 0.0) {
                a.hull = 0.0;
                return "Hecho";
            }
        return commands.Fail("El objetivo no se puede destruir");
    });
    const auto weaponArg = [](const CommandRegistry::Args& args, WeaponKind& kind) {
        if (args.empty()) return false;
        const std::string& w = args[0];
        if (w == "torreta") kind = WeaponKind::Turret;
        else if (w == "espinal") kind = WeaponKind::Spinal;
        else if (w == "misil") kind = WeaponKind::Missile;
        else if (w == "drones") kind = WeaponKind::Drone;
        else return false;
        return true;
    };
    commands.Add("disparar", "dispara al objetivo: disparar [torreta|espinal|misil|drones]; sin argumento, todo lo que este listo", [&, weaponArg](const CommandRegistry::Args& args) -> std::string {
        WeaponKind kind = WeaponKind::Turret;
        if (weaponArg(args, kind)) return g.Apply(Order(C::Fire, target, static_cast<int>(kind))) ? "Disparo" : commands.Fail("No se pudo");
        const int fired = g.Apply(Order(C::FireAll, target)).count;
        return fired > 0 ? std::to_string(fired) + " armas" : commands.Fail("Nada listo");
    });
    commands.Add("apuntar", "gira el rumbo a la solucion de tiro: apuntar [torreta|espinal|misil|drones]", [&, weaponArg](const CommandRegistry::Args& args) -> std::string {
        WeaponKind kind = WeaponKind::Spinal;
        weaponArg(args, kind);
        return g.Apply(Order(C::Aim, target, static_cast<int>(kind))) ? "Apuntando" : commands.Fail("Sin solucion");
    });
    commands.Add("alinear", "el rumbo sigue la solucion del canon espinal, como B", [&](const CommandRegistry::Args&) -> std::string {
        return g.Apply(Order(C::Track, target)) ? "Alineando" : commands.Fail("Sin solucion");
    });
    commands.Add("astro", "fija como objetivo el astro numero N de este sistema, como sale en los datos", [&](const CommandRegistry::Args& args) -> std::string {
        if (args.empty()) return commands.Fail("Uso: astro <indice>");
        target = TargetRef{Kind::Planet, g.NearestSystem(), std::atoi(args[0].c_str())};
        const std::optional<TargetInfo> info = g.Resolve(target);
        return info ? "Objetivo: " + info->name : commands.Fail("No existe");
    });
    commands.Add("atracar","atraca en la estacion objetivo; con 'ya', sin esperar al haz", [&](const CommandRegistry::Args& args) -> std::string {
        return g.Apply(Order(C::Dock, target, !args.empty() && args[0] == "ya" ? 1 : 0)) ? "Atracando" : commands.Fail("No se pudo");
    });
    commands.Add("soltar", "suelta las amarras", [&](const CommandRegistry::Args&) -> std::string {
        g.Apply(Order(C::Undock));
        return "Hecho";
    });
    commands.Add("apie", "baja a la cubierta de la estacion donde esta atracada", [&](const CommandRegistry::Args&) -> std::string { return g.Apply(Order(C::Disembark)) ? "A pie" : commands.Fail("Hay que estar atracada"); });
    commands.Add("abordo", "vuelve a la nave desde cualquier punto de la cubierta", [&](const CommandRegistry::Args&) -> std::string { return g.Apply(Order(C::Board, 1)) ? "A bordo" : commands.Fail("No estas a pie"); });
    commands.Add("pordentro", "se levanta de los mandos y anda por dentro de la nave (tecla I)", [&](const CommandRegistry::Args&) -> std::string {
        return g.Apply(Order(C::WalkAboard)) ? "Por dentro de la nave" : commands.Fail("Ahora no se puede");
    });
    commands.Add("consola", "dentro de la nave: usa la consola o la esclusa que haya a mano (tecla E)", [&](const CommandRegistry::Args&) -> std::string {
        return g.Apply(Order(C::Board)) ? "Hecho" : commands.Fail("No hay nada a mano");
    });
    commands.Add("pisar", "a pie: lleva al jugador a x z (m de la cubierta) mirando a grados, y a esa altura si se da, para probar", [&](const CommandRegistry::Args& args) -> std::string {
        if (!g.OnFoot() || args.size() < 2) return commands.Fail("Uso, a pie: pisar x z [grados] [altura]");
        eps::HumanoidState& body = g.Player();
        body.position = {std::atof(args[0].c_str()), body.position.y, std::atof(args[1].c_str())};
        if (args.size() > 2) body.yaw = std::atof(args[2].c_str()) * 3.14159265 / 180.0;
        if (args.size() > 3) body.position.y = std::atof(args[3].c_str());
        return "Hecho";
    });
    commands.Add("vistapie","cambia entre primera y tercera persona", [&](const CommandRegistry::Args&) -> std::string {
        g.ToggleFootView();
        return g.FirstPerson() ? "Primera persona" : "Tercera persona";
    });
    commands.Add("computador","fija el nivel del computador de punteria, para probar", [&](const CommandRegistry::Args& args) -> std::string {
        if (!args.empty()) g.Ship().computerTier = std::atoi(args[0].c_str());
        return std::to_string(g.Ship().computerTier);
    });
    commands.Add("orbitar", "circulariza alrededor de lo que domina aqui", [&](const CommandRegistry::Args&) -> std::string { return g.Apply(Order(C::Orbit)) ? "En orbita" : commands.Fail("No se pudo"); });
    commands.Add("seguir", "sigue tras perder la nave", [&](const CommandRegistry::Args&) -> std::string {
        g.Apply(Order(C::Continue));
        return "Hecho";
    });
    commands.Add("tutorial", "salta a un paso del tutorial, con su objetivo en pantalla: tutorial <paso> [leer]; sin nada, dice en cual esta", [&](const CommandRegistry::Args& args) -> std::string {
        Dialogue& talk = g.Conversation();
        if (!args.empty()) {
            if (talk.StepCount() == 0) talk.Start(MakeTutorial());
            talk.Resume(static_cast<std::size_t>(std::max(std::atoi(args[0].c_str()), 0)));
            if (args.size() < 2 || args[1] != "leer") talk.SkipLines();  // con "leer", empieza por sus lineas
        }
        if (!talk.Active()) return "Tutorial terminado (" + std::to_string(talk.StepCount()) + " pasos)";
        return "Paso " + std::to_string(talk.Step()) + " de " + std::to_string(talk.StepCount()) + ": " + (talk.Current()->objective.empty() ? std::string("solo diálogo") : talk.Current()->objective);
    });
}

}  // namespace game
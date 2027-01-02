#pragma once
// Engine-independent simulation of the on-deck boarding fight. Units: cm, seconds, degrees.
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <cstdlib>
#include <utility>
#include "RSGDeckLayout.h"

namespace Deck
{
struct V3
{
	float X = 0, Y = 0, Z = 0;
	V3() {}
	V3(float x, float y, float z) : X(x), Y(y), Z(z) {}
	V3 operator+(const V3& o) const { return V3(X + o.X, Y + o.Y, Z + o.Z); }
	V3 operator-(const V3& o) const { return V3(X - o.X, Y - o.Y, Z - o.Z); }
	V3 operator*(float s) const { return V3(X * s, Y * s, Z * s); }
	float Dot(const V3& o) const { return X * o.X + Y * o.Y + Z * o.Z; }
	float Len() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	float Len2() const { return std::sqrt(X * X + Y * Y); }
	V3 Norm() const { float l = Len(); return l > 1e-5f ? *this * (1 / l) : V3(1, 0, 0); }
};
inline float Clamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
const float Deg = 0.01745329f;
inline V3 DirOf(float yaw, float pitch) { float c = std::cos(pitch * Deg); return V3(c * std::cos(yaw * Deg), c * std::sin(yaw * Deg), std::sin(pitch * Deg)); }
inline float YawOf(const V3& d) { return std::atan2(d.Y, d.X) / Deg; }
inline float AngDiff(float a, float b) { float d = std::fmod(b - a, 360.f); if (d > 180) d -= 360; if (d < -180) d += 360; return d; }
inline float Turn(float a, float b, float step) { float d = AngDiff(a, b); return a + Clamp(d, -step, step); }

struct WeaponDef
{
	const char* Name; int Mag, Reserve, Pellets; bool Auto;
	float Damage, Interval, Reload, Spread, AdsSpread, Kick, Range, Zoom, Swap;
};
const int NumWeapons = 3;
inline const WeaponDef& WDef(int i)
{
	static const WeaponDef W[NumWeapons] = {
		{ "CARBINE", 30, 180, 1, true, 30.f, 0.095f, 1.9f, 2.2f, 0.25f, 0.75f, 3500.f, 0.68f, 0.35f },
		{ "SHOTGUN", 7, 35, 9, false, 17.f, 0.8f, 2.4f, 4.2f, 3.2f, 4.5f, 1100.f, 0.85f, 0.4f },
		{ "SIDEARM", 15, 999, 1, false, 36.f, 0.16f, 1.3f, 1.6f, 0.4f, 1.8f, 2200.f, 0.82f, 0.25f } };
	return W[i];
}

enum Kind { Pirate, Guard, Sailor };
enum State { Climbing, Moving, Fighting, Idle, Downed, Dead };
enum EvType { EvShot, EvImpact, EvFlesh, EvEnemyShot, EvGuardShot, EvKill, EvHurt, EvReload, EvReloadEnd, EvSwap, EvDry, EvBoard, EvCrewHit, EvCrewDown, EvCrewLost, EvRevived, EvPickup, EvWave, EvStep, EvLand, EvGuardDown, EvEnd };
struct Event { EvType Type; V3 A, B; int I; float F; };

struct Actor
{
	Kind K = Pirate; State S = Idle; int Look = 0;
	V3 Pos, Goal, From;
	float Yaw = 0, Hp = 100, MaxHp = 100, T = 0, Anim = 0, Speed = 0;
	float Cool = 1, Think = 0, Hold = 0, Flinch = 0, Seen = 0, Bleed = 0, Alert = 0, Stuck = 0, Fall = 0, Recoil = 0;
	int Burst = 0, Target = -1; // -1 player, >=0 actor index
	bool Crouch = false, Hunter = false, Heavy = false, Moving_ = false, Sees = false;
	std::vector<V3> Path; int PathI = 0;
	bool Alive() const { return S != State::Dead && S != Downed; }
	float Height() const { return K == Sailor ? 128.f : (Crouch ? 140.f : (Heavy ? 196.f : 180.f)); }
	V3 Chest() const { return Pos + V3(0, 0, Height() * 0.68f); }
	V3 Eye() const { return Pos + V3(0, 0, Height() * 0.9f); }
};

struct Input
{
	float Fwd = 0, Right = 0, DYaw = 0, DPitch = 0;
	bool Fire = false, FirePressed = false, Ads = false, Reload = false, Jump = false, Sprint = false, Crouch = false, Use = false;
	int Select = -1, Cycle = 0;
};

struct Config
{
	int Threat = 1, Boarders = 10, Security = 0, Kit = 0, Armor = 0;
	uint32_t Seed = 12345;
	bool God = false;
};

struct HitMark { float Yaw, T; };

class Sim
{
public:
	Config Cfg;
	// player
	V3 Pos, Vel;
	float Yaw = 0, Pitch = 0, KickP = 0, KickY = 0;
	float Hp = 100, MaxHp = 100, Armor = 0, MaxArmor = 0, SinceHurt = 10;
	float EyeH = 165, Ads = 0, Sprint = 0, Bob = 0, Land = 0, Kick = 0, Bloom = 0;
	bool Ground = true, Crouched = false;
	int Cur = 0, Next = -1;
	int Mag[NumWeapons], Res[NumWeapons];
	float Cool = 0, ReloadT = 0, SwapT = 0, StepAcc = 0;
	float HitT = 0, KillT = 0, HurtT = 0; bool HitHead = false;
	std::vector<HitMark> Marks;
	int UseTarget = -1; float UseT = 0;

	std::vector<Actor> Actors;
	std::vector<Event> Events;
	float KitCool[NumKits];
	int ToSpawn = 0, Total = 0, Kills = 0, Heads = 0, Shots = 0, Hits = 0, Wave = 0, Waves = 1, WaveLeft = 0, MaxAlive = 4;
	float Time = 0, SpawnT = 3, Lull = 0, EndT = 0;
	int Result = 0; // 0 running, 1 won, 2 player down, 3 crew lost

	static const int Cell = 50;
	static const int GW = 112, GH = 40;
	std::vector<uint8_t> Blocked;

	float Rand() { Rng ^= Rng << 13; Rng ^= Rng >> 17; Rng ^= Rng << 5; return (Rng & 0xFFFFFF) / 16777216.f; }
	float Rand(float a, float b) { return a + (b - a) * Rand(); }

	void Init(const Config& c)
	{
		Cfg = c; Rng = c.Seed * 2654435761u + 12345u; for (int i = 0; i < 8; ++i) Rand();
		Blocked.assign(GW * GH, 0);
		for (int x = 0; x < GW; ++x) for (int y = 0; y < GH; ++y)
		{
			V3 p = CellPos(x, y);
			bool b = p.X < MinX + 30 || p.X > MaxX - 30 || std::fabs(p.Y) > HalfW - 30;
			for (int i = 0; i < NumBoxes && !b; ++i)
			{
				const float* B = Boxes[i];
				b = p.X > B[0] - 38 && p.X < B[2] + 38 && p.Y > B[1] - 38 && p.Y < B[3] + 38;
			}
			Blocked[x + y * GW] = b;
		}
		Pos = V3(Start[0][0], Start[0][1], 0); Vel = V3(); Yaw = 0; Pitch = 0;
		MaxHp = Hp = 100; MaxArmor = Armor = 50.f + 35.f * c.Armor;
		for (int i = 0; i < NumWeapons; ++i) { Mag[i] = MagSize(i); Res[i] = WDef(i).Reserve; }
		for (int i = 0; i < NumKits; ++i) KitCool[i] = 0;
		Actors.clear(); Actors.reserve(64);
		for (int i = 0; i < NumCrew; ++i)
		{
			Actor a; a.K = Sailor; a.Look = i % 2; a.Pos = V3(CrewAt[i][0], CrewAt[i][1], 0); a.Hp = a.MaxHp = 100; a.Yaw = Rand(-20, 20); a.Anim = Rand(0, 6);
			Actors.push_back(a);
		}
		for (int i = 0; i < std::min(c.Security, NumGuards); ++i)
		{
			Actor a; a.K = Guard; a.Pos = V3(GuardAt[i][0], GuardAt[i][1], 0); a.Hp = a.MaxHp = 160.f + 60.f * c.Security; a.Cool = 1;
			Actors.push_back(a);
		}
		Total = ToSpawn = c.Boarders;
		Waves = Total > 16 ? 3 : (Total > 7 ? 2 : 1);
		MaxAlive = 3 + (c.Threat >= 3 ? 1 : 0) + (c.Security > 1 ? 1 : 0);
		NextWave(); Lull = 0; SpawnT = 2.5f;
	}

	int MagSize(int i) const { return WDef(i).Mag + (i == 0 ? 5 * Cfg.Kit : (i == 1 ? Cfg.Kit : 0)); }
	float ReloadTime(int i) const { return WDef(i).Reload * (1 - 0.12f * Cfg.Kit); }
	int Count(Kind k, bool alive = true) const { int n = 0; for (const Actor& a : Actors) if (a.K == k && (!alive || a.Alive())) ++n; return n; }
	int CrewLeft() const { int n = 0; for (const Actor& a : Actors) if (a.K == Sailor && a.S != State::Dead) ++n; return n; }
	int Remaining() const { return ToSpawn + Count(Pirate); }
	V3 Eye() const { return Pos + V3(0, 0, EyeH + std::sin(Bob * 2) * 1.6f * (1 - Ads) - Land * 8); }
	V3 Aim() const { return DirOf(Yaw + KickY, Pitch + KickP); }
	float Spread() const
	{
		const WeaponDef& w = WDef(Cur);
		float s = Lerp(w.Spread, w.AdsSpread, Ads) + Bloom * (1 - Ads * 0.6f);
		s += Clamp(Vel.Len2() / 450.f, 0, 1.5f) * (w.Pellets > 1 ? 0.5f : 1.2f) * (1 - Ads * 0.7f);
		if (!Ground) s += 3;
		if (Crouched) s *= 0.8f;
		return s;
	}

	// ---------- world queries ----------
	static V3 CellPos(int x, int y) { return V3(MinX + (x + .5f) * Cell, -HalfW + (y + .5f) * Cell, 0); }
	static int CX(float x) { return std::max(0, std::min(GW - 1, (int)((x - MinX) / Cell))); }
	static int CY(float y) { return std::max(0, std::min(GH - 1, (int)((y + HalfW) / Cell))); }

	// distance along ray to static geometry; n = surface normal
	float Trace(const V3& o, const V3& d, float maxT, V3* n = nullptr) const
	{
		float best = maxT; V3 bn(0, 0, 1);
		auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1)
		{
			float lo[3] = { x0, y0, z0 }, hi[3] = { x1, y1, z1 }, O[3] = { o.X, o.Y, o.Z }, D[3] = { d.X, d.Y, d.Z };
			float t0 = 0, t1 = best; int ax = -1; float sg = 0;
			for (int i = 0; i < 3; ++i)
			{
				if (std::fabs(D[i]) < 1e-7f) { if (O[i] < lo[i] || O[i] > hi[i]) return; continue; }
				float a = (lo[i] - O[i]) / D[i], b = (hi[i] - O[i]) / D[i], s = -1;
				if (a > b) { std::swap(a, b); s = 1; }
				if (a > t0) { t0 = a; ax = i; sg = s; }
				if (b < t1) t1 = b;
				if (t0 > t1) return;
			}
			if (ax < 0) return;
			best = t0; bn = V3(ax == 0 ? sg : 0, ax == 1 ? sg : 0, ax == 2 ? sg : 0);
		};
		for (int i = 0; i < NumBoxes; ++i) box(Boxes[i][0], Boxes[i][1], 0, Boxes[i][2], Boxes[i][3], Boxes[i][4]);
		box(MinX - 1400, -860, 0, MinX - 20, 860, 1250);       // deckhouse
		box(MaxX + 200, -HalfW - 30, -800, MaxX + 1500, HalfW + 30, 360); // forecastle
		if (d.Z < -1e-5f && o.Z > 0)
		{
			float t = -o.Z / d.Z; V3 p = o + d * t;
			if (t < best && p.X > MinX - 2200 && p.X < MaxX + 200 && std::fabs(p.Y) < HalfW + 30) { best = t; bn = V3(0, 0, 1); }
			else { float w = (-Freeboard - o.Z) / d.Z; if (w < best) { best = w; bn = V3(0, 0, 2); } }
		}
		if (n) *n = bn;
		return best;
	}
	bool Clear(const V3& a, const V3& b) const { V3 d = b - a; float l = d.Len(); return l < 1 || Trace(a, d * (1 / l), l) >= l - 0.5f; }

	bool WalkClear(const V3& a, const V3& b, float r = 30) const
	{
		V3 d = b - a; int n = (int)(d.Len2() / 25) + 1;
		for (int i = 0; i <= n; ++i)
		{
			V3 p = a + d * ((float)i / n);
			for (int k = 0; k < NumBoxes; ++k)
				if (p.X > Boxes[k][0] - r && p.X < Boxes[k][2] + r && p.Y > Boxes[k][1] - r && p.Y < Boxes[k][3] + r) return false;
		}
		return true;
	}

	// push a circle out of obstacles; feet height lets the player stand on low cover
	void Collide(V3& p, float r, float step) const
	{
		for (int it = 0; it < 2; ++it)
			for (int i = 0; i < NumBoxes; ++i)
			{
				const float* B = Boxes[i];
				if (p.Z >= B[4] - step) continue;
				float cx = Clamp(p.X, B[0], B[2]), cy = Clamp(p.Y, B[1], B[3]);
				float dx = p.X - cx, dy = p.Y - cy, d2 = dx * dx + dy * dy;
				if (d2 >= r * r) continue;
				if (d2 > 1e-4f) { float d = std::sqrt(d2); p.X = cx + dx / d * r; p.Y = cy + dy / d * r; }
				else
				{
					float o[4] = { p.X - B[0], B[2] - p.X, p.Y - B[1], B[3] - p.Y }; int m = 0;
					for (int k = 1; k < 4; ++k) if (o[k] < o[m]) m = k;
					if (m == 0) p.X = B[0] - r; else if (m == 1) p.X = B[2] + r; else if (m == 2) p.Y = B[1] - r; else p.Y = B[3] + r;
				}
			}
		p.X = Clamp(p.X, MinX + r, MaxX - r); p.Y = Clamp(p.Y, -HalfW + r, HalfW - r);
	}
	float FloorAt(const V3& p, float r, float step) const
	{
		float f = 0;
		for (int i = 0; i < NumBoxes; ++i)
		{
			const float* B = Boxes[i];
			if (B[4] <= p.Z + step && p.X > B[0] - r && p.X < B[2] + r && p.Y > B[1] - r && p.Y < B[3] + r) f = std::max(f, B[4]);
		}
		return f;
	}

	int FreeCell(const V3& p) const
	{
		int cx = CX(p.X), cy = CY(p.Y);
		for (int r = 0; r < 12; ++r)
		{
			int best = -1; float bd = 1e9f;
			for (int x = cx - r; x <= cx + r; ++x) for (int y = cy - r; y <= cy + r; ++y)
			{
				if (x < 0 || y < 0 || x >= GW || y >= GH || Blocked[x + y * GW]) continue;
				float d = (CellPos(x, y) - V3(p.X, p.Y, 0)).Len2();
				if (d < bd) { bd = d; best = x + y * GW; }
			}
			if (best >= 0) return best;
		}
		return cx + cy * GW;
	}

	void FindPath(Actor& a, const V3& goal)
	{
		a.Path.clear(); a.PathI = 0; a.Goal = goal; a.Stuck = 0;
		int s = FreeCell(a.Pos), g = FreeCell(goal);
		V3 gp = CellPos(g % GW, g / GW);
		if (WalkClear(a.Pos, gp, 28)) { a.Path.push_back(gp); return; }
		const int N = GW * GH;
		std::vector<float> cost(N, 1e9f); std::vector<int> prev(N, -1);
		typedef std::pair<float, int> Node; std::vector<Node> heap;
		auto cmp = [](const Node& l, const Node& r) { return l.first > r.first; };
		auto h = [&](int c) { float dx = (float)std::abs(c % GW - g % GW), dy = (float)std::abs(c / GW - g / GW); return std::max(dx, dy) + 0.414f * std::min(dx, dy); };
		cost[s] = 0; heap.push_back(Node(h(s), s));
		while (!heap.empty())
		{
			std::pop_heap(heap.begin(), heap.end(), cmp); int c = heap.back().second; heap.pop_back();
			if (c == g) break;
			int x = c % GW, y = c / GW;
			for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy)
			{
				if (!dx && !dy) continue;
				int nx = x + dx, ny = y + dy;
				if (nx < 0 || ny < 0 || nx >= GW || ny >= GH) continue;
				int n = nx + ny * GW;
				if (Blocked[n] || (dx && dy && (Blocked[nx + y * GW] || Blocked[x + ny * GW]))) continue;
				float nc = cost[c] + (dx && dy ? 1.414f : 1.f);
				if (nc < cost[n]) { cost[n] = nc; prev[n] = c; heap.push_back(Node(nc + h(n), n)); std::push_heap(heap.begin(), heap.end(), cmp); }
			}
		}
		if (prev[g] < 0) { a.Path.push_back(CellPos(s % GW, s / GW)); return; }
		std::vector<V3> raw;
		for (int c = g; c != -1; c = prev[c]) raw.push_back(CellPos(c % GW, c / GW));
		std::reverse(raw.begin(), raw.end());
		V3 cur = a.Pos; size_t i = 0;
		while (i < raw.size())
		{
			size_t j = i;
			while (j + 1 < raw.size() && j - i < 40 && WalkClear(cur, raw[j + 1], 28)) ++j;
			a.Path.push_back(raw[j]); cur = raw[j]; i = j + 1;
		}
	}

	void Ev(EvType t, V3 a = V3(), V3 b = V3(), int i = 0, float f = 0) { Event e; e.Type = t; e.A = a; e.B = b; e.I = i; e.F = f; Events.push_back(e); }

	void Tick(const Input& in, float dt)
	{
		dt = std::min(dt, 0.05f);
		Time += dt;
		HitT -= dt; KillT -= dt; HurtT = std::max(0.f, HurtT - dt * 1.5f);
		for (size_t i = 0; i < Marks.size();) { Marks[i].T -= dt; if (Marks[i].T <= 0) Marks.erase(Marks.begin() + i); else ++i; }
		if (Result) { EndT += dt; Input none; TickPlayer(none, dt); for (Actor& a : Actors) if (!a.Alive()) a.Fall += dt; return; }
		TickPlayer(in, dt);
		TickSpawns(dt);
		for (size_t i = 0; i < Actors.size(); ++i)
		{
			Actor& a = Actors[i];
			if (a.K == Pirate) TickPirate(a, dt); else if (a.K == Guard) TickGuard(a, dt); else TickSailor(a, (int)i, dt);
		}
		if (Hp <= 0) Finish(2);
		else if (CrewLeft() == 0) Finish(3);
		else if (Remaining() == 0) Finish(1);
	}

	// ---------- helpers for tests and the HUD ----------
	int PickTarget(float maxAng = 180) const
	{
		int best = -1; float bs = 1e9f; V3 e = Eye(), f = Aim();
		for (size_t i = 0; i < Actors.size(); ++i)
		{
			const Actor& a = Actors[i];
			if (a.K != Pirate || !a.Alive()) continue;
			V3 d = a.Chest() - e; float l = d.Len();
			float ang = std::acos(Clamp(d.Norm().Dot(f), -1, 1)) / Deg;
			if (ang > maxAng || !Clear(e, a.Chest())) continue;
			float s = l + ang * 20;
			if (s < bs) { bs = s; best = (int)i; }
		}
		return best;
	}

	// simple autopilot used by the automated test
	Actor BotNav; float BotT = 0;
	Input Bot(float dt, float skill = 1)
	{
		Input in; BotT += dt;
		int t = PickTarget();
		int down = -1;
		for (size_t i = 0; i < Actors.size(); ++i) if (Actors[i].K == Sailor && Actors[i].S == Downed) down = (int)i;
		V3 goal; bool go = false;
		if (t >= 0)
		{
			V3 d = Actors[t].Chest() - Eye();
			float wy = YawOf(d), wp = std::asin(Clamp(d.Norm().Z, -1, 1)) / Deg;
			float ey = AngDiff(Yaw, wy), ep = wp - (Pitch + KickP);
			float k = std::min(1.f, dt * 9 * skill);
			in.DYaw = ey * k + std::sin(Time * 7) * 0.15f / skill; in.DPitch = ep * k;
			in.Ads = d.Len() > 1200;
			if (std::fabs(ey) < 2.5f && std::fabs(ep) < 2.5f && d.Len() < (Cur == 1 ? 1500 : 6000)) { in.Fire = true; in.FirePressed = true; }
			in.Right = std::sin(Time * 1.3f) > 0 ? 0.6f : -0.6f;
		}
		else
		{
			if (Mag[Cur] < MagSize(Cur) / 2) in.Reload = true;
			if (down >= 0) { goal = Actors[down].Pos; go = true; }
			else for (const Actor& a : Actors) if (a.K == Pirate && a.Alive() && a.S != Climbing) { goal = a.Pos; go = true; break; }
		}
		if (Cur != 2 && Mag[Cur] == 0 && Res[Cur] == 0) in.Select = Cur + 1;
		if (down >= 0 && (Actors[down].Pos - Pos).Len2() < 180 && t < 0) { in.Use = true; return in; }
		if (go)
		{
			if (BotT > 0.7f || BotNav.Path.empty()) { BotT = 0; BotNav.Pos = V3(Pos.X, Pos.Y, 0); FindPath(BotNav, goal); }
			while (BotNav.PathI < (int)BotNav.Path.size() - 1 && (BotNav.Path[BotNav.PathI] - V3(Pos.X, Pos.Y, 0)).Len2() < 40) ++BotNav.PathI;
			if (!BotNav.Path.empty())
			{
				float ey = AngDiff(Yaw, YawOf(BotNav.Path[BotNav.PathI] - Pos));
				in.DYaw = ey * std::min(1.f, dt * 8); in.DPitch = -Pitch * std::min(1.f, dt * 5);
				in.Fwd = std::fabs(ey) < 60 ? 1.f : 0.f; in.Sprint = true;
			}
		}
		return in;
	}

	// staging helpers for automated screenshots
	int Stage(int look, V3 p, float yaw, bool crouch, bool run)
	{
		SpawnPirate(0, true); Actor& a = Actors.back();
		a.Look = look; a.Pos = a.From = p; a.Yaw = yaw; a.Crouch = crouch; a.Heavy = false; a.Moving_ = run; a.S = run ? Moving : Fighting; a.Hp = a.MaxHp = 100;
		return (int)Actors.size() - 1;
	}
	void StageClimb(int at, float t) { SpawnPirate(at); Actor& a = Actors.back(); a.Heavy = false; a.T = t; TickPirate(a, 0); }
	void StageFire() { Cool = 0; if (Mag[Cur] <= 0) Mag[Cur] = MagSize(Cur); Fire(); }
	void StageEnemyFire(int i, V3 to) { Actor& a = Actors[i]; a.Recoil = 1; V3 mz = Muzzle(a); Ev(EvEnemyShot, mz, to, -1, 0); }
	void StageEnd(int r) { Finish(r); }
	void StageLook(V3 p, V3 at)
	{
		Pos = V3(p.X, p.Y, 0); V3 d = at - Eye();
		Yaw = YawOf(d); Pitch = std::asin(Clamp(d.Norm().Z, -1, 1)) / Deg;
		for (Actor& a : Actors) if (a.K == Pirate && a.S != Climbing) a.Yaw = YawOf(Pos - a.Pos);
	}

	void SpawnPirate(int at, bool instant = false)
	{
		Actor a; a.K = Pirate; a.Look = (int)(Rand() * 3) % 3;
		a.From = V3(SpawnAt[at][0], SpawnAt[at][1], 0);
		a.Heavy = Cfg.Threat >= 2 && Rand() < 0.12f + 0.04f * Cfg.Threat;
		a.Hp = a.MaxHp = (a.Heavy ? 190.f : 100.f) + 8.f * (Cfg.Threat - 1);
		a.Hunter = (Spawned++ % 5) == 1 || (Spawned % 5) == 4 || Rand() < 0.15f;
		a.Speed = Rand(340, 420) * (a.Heavy ? 0.8f : 1.f) * (a.Hunter ? 1.2f : 1.f);
		a.Yaw = a.From.Y > 0 ? -90.f : 90.f;
		a.Cool = Rand(0.6f, 1.2f); a.Anim = Rand(0, 1);
		if (instant) { a.S = Moving; a.Pos = a.From; }
		else { a.S = Climbing; a.Pos = a.From + V3(0, a.From.Y > 0 ? 140.f : -140.f, -380); }
		--ToSpawn; --WaveLeft;
		Ev(EvBoard, a.From, V3(), (int)Actors.size());
		Actors.push_back(a);
	}

	void Damage(int i, float dmg, const V3& at, bool head, bool byPlayer)
	{
		Actor& a = Actors[i];
		if (!a.Alive()) return;
		a.Hp -= dmg; a.Flinch = 1;
		if (byPlayer) { HitT = 0.18f; HitHead = head; }
		if (a.K == Sailor)
		{
			if (a.Alert <= 0) { Ev(EvCrewHit, a.Pos, V3(), i); a.Alert = 6; }
			if (a.Hp <= 0) { a.Hp = 0; a.S = Downed; a.Bleed = 25; a.Fall = 0; Ev(EvCrewDown, a.Pos, V3(), i); }
			return;
		}
		if (a.K == Pirate && byPlayer && a.S != Climbing && (!a.Hunter || Rand() < 0.3f)) { a.Target = -1; a.Hunter = false; }
		if (a.Hp > 0) return;
		a.Hp = 0; a.S = State::Dead; a.Fall = 0; a.Moving_ = false;
		if (a.K == Guard) { Ev(EvGuardDown, a.Pos, V3(), i); return; }
		if (a.Pos.Z < 0 || a.Pos.Z > 0) a.Pos = a.From;
		if (std::fabs(a.Pos.Y) > HalfW - 40) a.Pos = a.From;
		++Kills;
		if (byPlayer) { KillT = 0.35f; if (head) ++Heads; }
		// scavenge a little ammo
		Res[0] = std::min(WDef(0).Reserve + 60, Res[0] + 12);
		Res[1] = std::min(WDef(1).Reserve + 10, Res[1] + 2);
		Ev(EvKill, at, a.Pos, i, (byPlayer ? 1.f : 0.f) + (head ? 2.f : 0.f));
	}

private:
	uint32_t Rng = 1;
	int Spawned = 0;
	float Queued = 0;

	void Finish(int r)
	{
		Result = r; EndT = 0; UseTarget = -1; UseT = 0; ReloadT = 0; SwapT = 0;
		for (Actor& a : Actors)
		{
			a.Moving_ = false;
			if (r == 1 && a.K == Sailor && a.S == Downed) { a.S = Idle; a.Hp = 30; }
		}
		Ev(EvEnd, V3(), V3(), r);
	}

	void NextWave()
	{
		++Wave;
		int left = Waves - Wave + 1;
		WaveLeft = left <= 1 ? ToSpawn : (ToSpawn + left - 1) / left;
		Ev(EvWave, V3(), V3(), Wave, (float)WaveLeft);
	}

	void TickSpawns(float dt)
	{
		if (ToSpawn <= 0) return;
		int alive = Count(Pirate);
		if (WaveLeft <= 0)
		{
			if (alive <= 1) { Lull += dt; if (Lull > (alive ? 6.f : 3.f)) { Lull = 0; NextWave(); SpawnT = 1; } }
			return;
		}
		SpawnT -= dt;
		if (SpawnT > 0 || alive >= MaxAlive) return;
		int at = 0;
		bool flank = (Spawned % 5) == 1 || (Spawned % 5) == 3;
		for (int tries = 0; tries < 16; ++tries)
		{
			at = (int)(Rand() * NumSpawns) % NumSpawns;
			V3 p(SpawnAt[at][0], SpawnAt[at][1], 0);
			if ((p - Pos).Len2() < 1100) continue;
			if (flank ? p.X > 600 : (p.X < 0 && Rand() < 0.8f)) continue;
			bool busy = false;
			for (const Actor& a : Actors) if (a.S == Climbing && (a.From - p).Len2() < 10) busy = true;
			if (!busy) break;
		}
		SpawnPirate(at);
		SpawnT = Rand(1.2f, 2.6f) - 0.15f * Cfg.Threat;
	}

	void HurtPlayer(float dmg, const V3& from)
	{
		if (Cfg.God) dmg = 0;
		float ab = std::min(Armor, dmg * 0.65f); Armor -= ab; Hp -= dmg - ab;
		SinceHurt = 0; HurtT = std::min(1.f, HurtT + 0.35f);
		HitMark m; m.Yaw = YawOf(from - Pos); m.T = 1.2f; Marks.push_back(m);
		if (Marks.size() > 8) Marks.erase(Marks.begin());
		KickP += Rand(0.2f, 0.8f); KickY += Rand(-0.5f, 0.5f);
		Ev(EvHurt, from, V3(), 0, dmg);
	}

	void TickPlayer(const Input& in, float dt)
	{
		Yaw += in.DYaw; Pitch = Clamp(Pitch + in.DPitch, -85, 85);
		if (Yaw > 360 || Yaw < -360) Yaw = std::fmod(Yaw, 360.f);
		float rec = std::exp(-dt * 9); KickP *= rec; KickY *= rec; Kick *= std::exp(-dt * 16); Land *= std::exp(-dt * 8);
		Bloom = std::max(0.f, Bloom - dt * 5);

		SinceHurt += dt;
		if (!Result && SinceHurt > 4.5f) Hp = std::min(MaxHp, Hp + 14 * dt);

		// movement
		Crouched = in.Crouch && Ground;
		bool wantAds = in.Ads && ReloadT <= 0 && SwapT <= 0;
		bool sprint = in.Sprint && in.Fwd > 0.3f && !wantAds && !Crouched && !in.Fire;
		Ads = Clamp(Ads + (wantAds ? 1 : -1) * dt * 7, 0, 1);
		Sprint = Clamp(Sprint + (sprint ? 1 : -1) * dt * 6, 0, 1);
		float targetEye = Result == 2 ? 35.f : (Crouched ? 105.f : 165.f);
		EyeH += (targetEye - EyeH) * std::min(1.f, dt * 10);
		V3 f = DirOf(Yaw, 0), r(-f.Y, f.X, 0);
		V3 wish = f * in.Fwd + r * in.Right; float wl = wish.Len2(); if (wl > 1) wish = wish * (1 / wl);
		float sp = sprint ? 640.f : (Crouched ? 220.f : Lerp(430.f, 250.f, Ads));
		float acc = std::min(1.f, dt * (Ground ? 12.f : 2.5f));
		Vel.X += (wish.X * sp - Vel.X) * acc; Vel.Y += (wish.Y * sp - Vel.Y) * acc;
		if (in.Jump && Ground && !Crouched) { Vel.Z = 480; Ground = false; }
		Vel.Z -= 1400 * dt;
		V3 old = Pos;
		Pos = Pos + Vel * dt;
		Collide(Pos, 32, 30);
		for (const Actor& a : Actors)
			if (a.Alive() && a.S != Climbing && Pos.Z < 150)
			{
				V3 d = Pos - a.Pos; d.Z = 0; float l = d.Len2();
				if (l < 60 && l > 0.1f) { Pos = Pos + d * ((60 - l) / l); Collide(Pos, 32, 30); }
			}
		float fl = FloorAt(Pos, 22, 30);
		if (Pos.Z <= fl)
		{
			if (!Ground && Vel.Z < -300) { Land = 1; Ev(EvLand); }
			Pos.Z = fl; Vel.Z = 0; Ground = true;
		}
		else if (Pos.Z > fl + 1) Ground = false;
		float moved = (Pos - old).Len2();
		if (Ground && moved > 0.01f)
		{
			Bob += moved * 0.022f; StepAcc += moved;
			if (StepAcc > 190) { StepAcc = 0; Ev(EvStep, Pos, V3(), 0, sprint ? 1.f : 0.6f); }
		}
		if (Result) return;

		// pickups and revives
		for (int i = 0; i < NumKits; ++i)
		{
			KitCool[i] -= dt;
			V3 k(KitAt[i][0], KitAt[i][1], 0);
			bool need = Hp < MaxHp - 5 || Armor < MaxArmor - 5 || Res[0] < WDef(0).Reserve / 2;
			if (KitCool[i] <= 0 && need && (k - Pos).Len2() < 110)
			{
				Hp = MaxHp; Armor = MaxArmor; Res[0] = std::max(Res[0], WDef(0).Reserve); Res[1] = std::max(Res[1], WDef(1).Reserve);
				KitCool[i] = 30; Ev(EvPickup, k, V3(), i);
			}
		}
		int ut = -1; float ud = 230;
		for (size_t i = 0; i < Actors.size(); ++i)
			if (Actors[i].K == Sailor && Actors[i].S == Downed) { float d = (Actors[i].Pos - Pos).Len2(); if (d < ud) { ud = d; ut = (int)i; } }
		if (ut != UseTarget) UseT = 0;
		UseTarget = ut;
		if (ut >= 0 && in.Use)
		{
			UseT += dt / 2.f;
			if (UseT >= 1) { Actor& a = Actors[ut]; a.S = Idle; a.Hp = 60; a.Alert = 4; UseT = 0; UseTarget = -1; Ev(EvRevived, a.Pos, V3(), ut); }
		}
		else UseT = std::max(0.f, UseT - dt);

		// weapons
		Cool -= dt;
		int sel = in.Select >= 0 ? in.Select : (in.Cycle ? (Cur + in.Cycle + NumWeapons) % NumWeapons : -1);
		if (sel >= 0 && sel < NumWeapons && sel != Cur && SwapT <= 0) { Next = sel; SwapT = WDef(sel).Swap; ReloadT = 0; Ev(EvSwap, V3(), V3(), sel); }
		if (SwapT > 0)
		{
			SwapT -= dt;
			if (Next >= 0 && SwapT <= WDef(Next).Swap * 0.5f) { Cur = Next; Next = -1; }
			return;
		}
		const WeaponDef& w = WDef(Cur);
		if (ReloadT > 0)
		{
			ReloadT -= dt;
			if (ReloadT <= 0) { int n = std::min(MagSize(Cur) - Mag[Cur], Res[Cur]); Mag[Cur] += n; if (Cur != 2) Res[Cur] -= n; Ev(EvReloadEnd, V3(), V3(), Cur); }
			else if (!(Cur == 1 && in.FirePressed && Mag[Cur] > 0)) return;
			else ReloadT = 0;
		}
		if (Mag[Cur] < MagSize(Cur) && Res[Cur] > 0 && (in.Reload || (Mag[Cur] == 0 && Cool <= 0)))
		{
			ReloadT = ReloadTime(Cur); Ev(EvReload, V3(), V3(), Cur, ReloadT); return;
		}
		Queued -= dt;
		if (!w.Auto && in.FirePressed) Queued = 0.25f;
		bool trig = w.Auto ? in.Fire : Queued > 0;
		if (trig && Cool <= 0)
		{
			if (Mag[Cur] <= 0) { Cool = 0.3f; Queued = 0; Ev(EvDry); return; }
			if (Sprint > 0.5f) return;
			Fire();
		}
	}

	// ray vs actor: returns distance or -1
	float HitActor(const Actor& a, const V3& o, const V3& d, bool& head) const
	{
		float H = a.Height(); head = false;
		V3 f = DirOf(a.Yaw, 0);
		V3 hc = a.Pos + f * (a.Crouch ? 15.f : 12.f) + V3(0, 0, H - 15);
		V3 m = hc - o; float t = m.Dot(d);
		float hr = 15;
		if (t > 0 && (m - d * t).Len() < hr) { head = true; return t; }
		// body as a vertical cylinder
		float ox = o.X - a.Pos.X, oy = o.Y - a.Pos.Y, A = d.X * d.X + d.Y * d.Y, R = 27;
		if (A < 1e-6f) return -1;
		float B = ox * d.X + oy * d.Y, C = ox * ox + oy * oy - R * R, disc = B * B - A * C;
		if (disc < 0) return -1;
		float t0 = (-B - std::sqrt(disc)) / A, t1 = (-B + std::sqrt(disc)) / A;
		if (t1 < 0) return -1;
		for (int k = 0; k < 3; ++k)
		{
			float tt = std::max(0.f, Lerp(t0, t1, k * 0.5f)); float z = o.Z + d.Z * tt - a.Pos.Z;
			if (z > 0 && z < H - 24) return tt;
		}
		return -1;
	}

	void Fire()
	{
		const WeaponDef& w = WDef(Cur);
		--Mag[Cur]; ++Shots; Cool = w.Interval; Queued = 0;
		V3 o = Eye(), f = Aim();
		V3 r = V3(-f.Y, f.X, 0).Norm(), u(f.Y * r.Z - f.Z * r.Y, f.Z * r.X - f.X * r.Z, f.X * r.Y - f.Y * r.X);
		float spread = std::tan(Spread() * Deg);
		float dmgK = 1 + 0.15f * Cfg.Kit;
		bool any = false;
		for (int p = 0; p < w.Pellets; ++p)
		{
			float ang = Rand(0, 6.2832f), rad = std::sqrt(Rand()) * spread;
			V3 d = (f + r * (std::cos(ang) * rad) + u * (std::sin(ang) * rad)).Norm();
			V3 n; float t = Trace(o, d, 12000, &n);
			int hit = -1; bool head = false;
			for (size_t i = 0; i < Actors.size(); ++i)
			{
				const Actor& a = Actors[i];
				if (a.K != Pirate || !a.Alive()) continue;
				bool h; float th = HitActor(a, o, d, h);
				if (th >= 0 && th < t) { t = th; hit = (int)i; head = h; }
			}
			V3 at = o + d * t;
			if (p == 0) Ev(EvShot, o, at, Cur);
			else if (p % 3 == 0) Ev(EvShot, o, at, Cur, 1);
			if (hit >= 0)
			{
				any = true;
				float fall = t > w.Range ? Lerp(1.f, w.Pellets > 1 ? 0.25f : 0.65f, Clamp((t - w.Range) / w.Range, 0, 1)) : 1.f;
				if (p % 2 == 0) Ev(EvFlesh, at, d * -1.f);
				Damage(hit, w.Damage * dmgK * fall * (head ? (w.Pellets > 1 ? 1.5f : 2.6f) : 1.f), at, head, true);
			}
			else if (t < 11999 && (p < 4)) Ev(EvImpact, at, n, 0);
		}
		if (any) ++Hits;
		float k = w.Kick * (1 - 0.1f * Cfg.Kit) * Lerp(1.f, 0.7f, Ads) * (Crouched ? 0.8f : 1.f);
		KickP += k; Pitch = Clamp(Pitch + k * 0.25f, -85, 85); KickY += Rand(-0.45f, 0.45f) * k;
		Kick = 1; Bloom = std::min(2.5f, Bloom + (w.Auto ? 0.28f : 1.f));
	}

	// ---------- AI ----------
	V3 TargetPos(int t) const { return t < 0 ? Pos + V3(0, 0, EyeH * 0.75f) : Actors[t].Chest(); }
	bool TargetOk(int t) const { return t < 0 || Actors[t].Alive(); }

	bool Follow(Actor& a, float dt)
	{
		if (a.PathI >= (int)a.Path.size()) { a.Moving_ = false; return true; }
		V3 d = a.Path[a.PathI] - a.Pos; d.Z = 0; float l = d.Len2();
		float st = a.Speed * dt * (a.Flinch > 0.3f ? 0.5f : 1.f);
		if (l <= std::max(st, 15.f)) { a.Pos = a.Pos + d * (l > 0 ? std::min(1.f, st / l) : 0.f); ++a.PathI; }
		else { a.Pos = a.Pos + d * (st / l); a.Yaw = Turn(a.Yaw, YawOf(d), 420 * dt); }
		for (const Actor& o : Actors)
			if (&o != &a && o.Alive() && o.S != Climbing)
			{
				V3 s = a.Pos - o.Pos; s.Z = 0; float sl = s.Len2();
				if (sl < 70 && sl > 0.1f) a.Pos = a.Pos + s * ((70 - sl) / sl * std::min(1.f, dt * 5));
			}
		Collide(a.Pos, 26, 0);
		a.Anim += st / 230.f; a.Moving_ = true; a.Stuck += dt;
		return a.PathI >= (int)a.Path.size() || a.Stuck > 14;
	}

	void ChooseTarget(Actor& a)
	{
		if (a.Hunter)
		{
			int best = -1; float bd = 1e9f;
			for (size_t i = 0; i < Actors.size(); ++i)
				if (Actors[i].K == Sailor && Actors[i].Alive()) { float d = (Actors[i].Pos - a.Pos).Len2() + Rand(0, 600); if (d < bd) { bd = d; best = (int)i; } }
			// a player standing close still gets priority
			if (best >= 0 && !((Pos - a.Pos).Len2() < 900 && Clear(a.Eye(), Pos + V3(0, 0, EyeH)))) { a.Target = best; return; }
			if (best < 0) a.Hunter = false;
		}
		a.Target = -1;
		float bd = (Pos - a.Pos).Len2();
		for (size_t i = 0; i < Actors.size(); ++i)
			if (Actors[i].K == Guard && Actors[i].Alive()) { float d = (Actors[i].Pos - a.Pos).Len2() * 1.3f; if (d < bd) { bd = d; a.Target = (int)i; } }
	}

	void ChooseSpot(Actor& a)
	{
		V3 tp = TargetPos(a.Target); tp.Z = 0;
		bool crew = a.Target >= 0 && Actors[a.Target].K == Sailor;
		float want = crew ? 750.f : (a.Heavy ? 900.f : Rand(1000, 2000));
		V3 best = tp; float bs = -1e9f;
		for (int i = 0; i < 14; ++i)
		{
			float base = YawOf(a.Pos - tp), ang = base + Rand(-70, 70);
			V3 p = tp + DirOf(ang, 0) * (want * Rand(0.6f, 1.3f));
			int c = FreeCell(p); p = CellPos(c % GW, c / GW);
			if (p.X < -2000 && !crew) continue;
			float s = -(p - a.Pos).Len2() * 0.4f + Rand(0, 300);
			V3 aim = TargetPos(a.Target);
			if (Clear(p + V3(0, 0, 160), aim)) { s += 1500; if (!Clear(p + V3(0, 0, 90), aim)) s += 500; }
			for (const Actor& o : Actors) if (&o != &a && o.K == Pirate && o.Alive() && ((o.Goal - p).Len2() < 250 || (o.Pos - p).Len2() < 200)) s -= 800;
			if (s > bs) { bs = s; best = p; }
		}
		FindPath(a, best); a.S = Moving; a.Crouch = false; a.Hold = 0;
	}

	void TickPirate(Actor& a, float dt)
	{
		a.T += dt; a.Flinch = std::max(0.f, a.Flinch - dt * 5); a.Recoil = std::max(0.f, a.Recoil - dt * 8);
		if (!a.Alive()) { a.Fall += dt; return; }
		if (a.S == Climbing)
		{
			float side = a.From.Y > 0 ? 1.f : -1.f;
			const float up = 2.0f, over = 0.6f;
			if (a.T < up) a.Pos = a.From + V3(0, side * 140, Lerp(-380, -20, a.T / up));
			else if (a.T < up + over) { float k = (a.T - up) / over; a.Pos = a.From + V3(0, side * 140 * (1 - k), -20 * (1 - k) + std::sin(k * 3.1416f) * 70); }
			else { a.Pos = a.From; a.S = Moving; a.Path.clear(); a.T = 0; }
			return;
		}
		a.Cool -= dt; a.Think -= dt; a.Hold += dt;
		if (a.Think <= 0)
		{
			a.Think = Rand(0.25f, 0.4f);
			if (!TargetOk(a.Target) || a.Path.empty()) { ChooseTarget(a); if (a.S == Moving || !TargetOk(a.Target)) ChooseSpot(a); }
			V3 tp = TargetPos(a.Target);
			bool sees = (tp - a.Pos).Len2() < 5500 && Clear(a.Pos + V3(0, 0, 160), tp);
			if (sees && !a.Sees) a.Cool = std::max(a.Cool, Rand(0.45f, 0.9f) - 0.06f * Cfg.Threat);
			a.Sees = sees;
			if (a.S == Moving && sees && a.Hold > 1.0f)
			{
				float d = (tp - a.Pos).Len2();
				bool crew = a.Target >= 0 && Actors[a.Target].K == Sailor;
				if (d < (crew ? 1500.f : 3000.f) && Rand() < 0.5f) Engage(a);
			}
			if (a.S == Fighting)
			{
				a.Seen = sees ? 0 : a.Seen + 0.3f;
				if (a.Seen > 1.8f || (a.Hold > 7 && a.Burst <= 0 && Rand() < 0.25f)) { a.Seen = 0; ChooseTarget(a); ChooseSpot(a); }
			}
		}
		if (a.S == Moving)
		{
			if (!a.Path.empty() && Follow(a, dt)) Engage(a);
			return;
		}
		// fighting
		V3 tp = TargetPos(a.Target);
		a.Yaw = Turn(a.Yaw, YawOf(tp - a.Pos), 300 * dt);
		if (a.Cool > 0 || !a.Sees || !TargetOk(a.Target)) return;
		if (a.Burst <= 0)
		{
			// cap how many boarders open fire on the player at once
			if (a.Target < 0)
			{
				int firing = 0;
				for (const Actor& o : Actors) if (&o != &a && o.K == Pirate && o.Alive() && o.Target < 0 && o.Burst > 0) ++firing;
				if (firing >= 2) { a.Cool = Rand(0.3f, 0.7f); return; }
			}
			a.Burst = a.Heavy ? 5 : 2 + (int)(Rand() * 3);
		}
		--a.Burst;
		a.Cool = a.Burst > 0 ? 0.13f : Rand(1.2f, 2.1f) - 0.07f * Cfg.Threat;
		V3 mz = Muzzle(a);
		if (!Clear(mz, tp) && !Clear(a.Pos + V3(0, 0, 160), tp)) { a.Burst = 0; return; }
		float d = (tp - a.Pos).Len2();
		float acc = Clamp(0.40f - d / 9000.f, 0.12f, 0.40f) + 0.02f * (Cfg.Threat - 1);
		float dmg = 6.2f + 0.5f * Cfg.Threat;
		if (a.Target < 0)
		{
			if (Vel.Len2() > 300) acc *= 0.7f;
			if (Crouched) acc *= 0.8f;
			if (!Clear(a.Pos + V3(0, 0, 160), Pos + V3(0, 0, EyeH * 0.5f))) acc *= 0.6f; // partly behind cover
		}
		else if (Actors[a.Target].K == Sailor) { acc = 0.5f; dmg = 10.f + Cfg.Threat; }
		else { acc = 0.3f; dmg = 8; }
		bool hit = Rand() < acc;
		V3 end = tp;
		if (hit) { if (a.Target < 0) { end = tp + V3(0, 0, -30); HurtPlayer(dmg, a.Pos); } else Damage(a.Target, dmg, tp, false, false); }
		else
		{
			V3 dir = (tp + V3(Rand(-120, 120), Rand(-120, 120), Rand(-60, 90)) - mz).Norm(); V3 n;
			float t = Trace(mz, dir, 8000, &n); end = mz + dir * t;
			if (t < 7999 && (end - Pos).Len() < 2500) Ev(EvImpact, end, n, 1);
		}
		a.Recoil = 1;
		Ev(EvEnemyShot, mz, end, a.Target, hit ? 1.f : 0.f);
	}

	void Engage(Actor& a)
	{
		a.S = Fighting; a.Moving_ = false; a.Hold = 0; a.Seen = 0; a.Burst = 0;
		a.Cool = std::max(a.Cool, 0.4f);
		V3 tp = TargetPos(a.Target);
		a.Crouch = Rand() < 0.55f && Clear(a.Pos + V3(0, 0, 125), tp);
		if (a.Path.empty()) a.Path.push_back(a.Pos);
	}

public:
	static V3 Muzzle(const Actor& a)
	{
		V3 f = DirOf(a.Yaw, 0), r(-f.Y, f.X, 0);
		float s = a.Heavy ? 1.1f : 1.f;
		return a.Pos + (f * (a.Crouch ? 83.f : 79.f) + r * 8.f + V3(0, 0, a.Crouch ? 105.f : 140.f)) * s;
	}

private:
	void TickGuard(Actor& a, float dt)
	{
		a.Flinch = std::max(0.f, a.Flinch - dt * 5); a.Recoil = std::max(0.f, a.Recoil - dt * 8);
		if (!a.Alive()) { a.Fall += dt; return; }
		a.Cool -= dt; a.Think -= dt;
		if (a.Think <= 0)
		{
			a.Think = 0.4f; int best = -1; float bd = 4500;
			for (size_t i = 0; i < Actors.size(); ++i)
			{
				const Actor& o = Actors[i];
				if (o.K != Pirate || !o.Alive() || o.S == Climbing) continue;
				float d = (o.Pos - a.Pos).Len2();
				if (d < bd && Clear(a.Eye(), o.Chest())) { bd = d; best = (int)i; }
			}
			a.Target = best; a.S = best >= 0 ? Fighting : Idle;
		}
		if (a.S != Fighting || a.Target < 0 || !Actors[a.Target].Alive()) { a.Yaw = Turn(a.Yaw, 0, 90 * dt); if (a.S == Fighting) { a.S = Idle; a.Think = 0; } return; }
		V3 tp = Actors[a.Target].Chest();
		a.Yaw = Turn(a.Yaw, YawOf(tp - a.Pos), 300 * dt);
		if (a.Cool > 0) return;
		if (a.Burst <= 0) a.Burst = 3;
		--a.Burst; a.Cool = a.Burst > 0 ? 0.14f : Rand(1.0f, 1.8f) - 0.15f * Cfg.Security;
		bool hit = Rand() < 0.3f + 0.05f * Cfg.Security;
		V3 end = hit ? tp : tp + V3(Rand(-100, 100), Rand(-100, 100), Rand(-50, 80));
		a.Recoil = 1; Ev(EvGuardShot, Muzzle(a), end, a.Target, hit ? 1.f : 0.f);
		if (hit) Damage(a.Target, 16, tp, false, false);
	}

	void TickSailor(Actor& a, int i, float dt)
	{
		a.Anim += dt; a.Alert -= dt; a.Flinch = std::max(0.f, a.Flinch - dt * 4);
		if (a.S == Downed) { a.Fall += dt; a.Bleed -= dt; if (a.Bleed <= 0 && !(UseTarget == i && UseT > 0)) { a.S = State::Dead; Ev(EvCrewLost, a.Pos, V3(), i); } }
		else if (a.S == State::Dead) a.Fall += dt;
	}
};
}

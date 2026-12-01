"use strict";

// The recorder is also usable by Node checks. Rendering stays in the browser.
((root) => {
    const MAX_SAMPLES = 180;
    const MAX_EVENTS = 1000;
    const MAX_TRAIL = 60;
    const colors = { hunter: "#91ceb7", merchant: "#e9bb73", raider: "#ee969f", seeker: "#b6a2ff" };
    const number = (value) => Number.isFinite(Number(value)) ? Number(value) : 0;
    const point = (location, size = 768) => location?.chunk && location?.local
        ? { x: number(location.chunk.x) + number(location.local.x) / size,
            y: number(location.chunk.y) + number(location.local.y) / size } : null;

    class Recorder {
        constructor() { this.reset(null); }
        reset(session) {
            this.session = session;
            this.samples = [];
            this.events = [];
            this.trails = new Map();
            this.gaps = [];
            this.newestEvent = 0n;
        }
        receive(snapshot) {
            const time = number(snapshot.simulation_seconds);
            if (snapshot.session_id !== this.session || time < (this.samples.at(-1)?.time ?? 0)) this.reset(snapshot.session_id);
            const oldest = BigInt(snapshot.event_window?.oldest_id || "0");
            if (this.newestEvent > 0n && oldest > this.newestEvent + 1n) {
                this.gaps.push({ from: String(this.newestEvent + 1n), to: String(oldest - 1n), time });
                if (this.gaps.length > 100) this.gaps.shift();
            }
            for (const event of snapshot.events) {
                const id = BigInt(event.id);
                if (id > this.newestEvent) this.events.push(event);
            }
            for (const event of snapshot.events) if (BigInt(event.id) > this.newestEvent) this.newestEvent = BigInt(event.id);
            this.events = this.events.slice(-MAX_EVENTS);
            if (this.samples.length && time <= this.samples.at(-1).time + .25) return;
            this.samples.push({ time, villages: snapshot.villages.map((town) => ({
                id: String(town.id), safety: number(town.mood?.safety_score),
                supply: number(town.economy?.supply_score), prosperity: number(town.economy?.prosperity_score)
            })) });
            if (this.samples.length > MAX_SAMPLES) this.samples.shift();
            const active = new Set();
            for (const npc of snapshot.npcs) {
                const id = String(npc.id), position = point(npc.location, snapshot.world_map?.chunk_size);
                active.add(id);
                if (!position) continue;
                const trail = this.trails.get(id) || [];
                const previous = trail.at(-1);
                if (!previous || Math.hypot(previous.x - position.x, previous.y - position.y) > .005) trail.push(position);
                this.trails.set(id, trail.slice(-MAX_TRAIL));
            }
            for (const id of this.trails.keys()) if (!active.has(id)) this.trails.delete(id);
        }
        export(snapshot) {
            return { schema: "gemdoka_observation_1", session_id: this.session,
                retention: { samples: MAX_SAMPLES, events: MAX_EVENTS, trail: MAX_TRAIL },
                samples: this.samples, events: this.events, event_gaps: this.gaps, latest_snapshot: snapshot };
        }
    }

    function create({ byId, selectNpc, selectVillage }) {
        const recorder = new Recorder();
        let snapshot, village = "", selectedNpc = "", hits = [];
        const map = byId("world-observation-map"), trend = byId("world-observation-trend");
        const text = (id, value) => { byId(id).textContent = value; };
        function canvas(node, height) {
            const width = Math.max(260, node.clientWidth), dpr = Math.min(2, window.devicePixelRatio || 1);
            node.width = Math.round(width * dpr);
            node.height = Math.round(height * dpr);
            const ctx = node.getContext("2d");
            ctx.scale(dpr, dpr);
            ctx.clearRect(0, 0, width, height);
            ctx.font = "12px 'Segoe UI', 'Malgun Gothic', sans-serif";
            return { ctx, width, height };
        }
        function drawMap() {
            const { ctx, width, height } = canvas(map, 420);
            const towns = snapshot.villages;
            if (!towns.length) return;
            const focused = towns.find(t => String(t.id) === village);
            const minX = focused ? number(focused.chunk.x) - 3 : Math.min(...towns.map(t => number(t.chunk?.x))) - 3;
            const maxX = focused ? number(focused.chunk.x) + 4 : Math.max(...towns.map(t => number(t.chunk?.x))) + 4;
            const minY = focused ? number(focused.chunk.y) - 3 : Math.min(...towns.map(t => number(t.chunk?.y))) - 3;
            const maxY = focused ? number(focused.chunk.y) + 4 : Math.max(...towns.map(t => number(t.chunk?.y))) + 4;
            const scale = Math.min((width - 50) / (maxX - minX), (height - 45) / (maxY - minY));
            const left = (width - (maxX - minX) * scale) / 2, top = 20;
            const project = (p) => ({ x: left + (p.x - minX) * scale, y: top + (p.y - minY) * scale });
            const dot = (p, radius, color) => {
                ctx.fillStyle = color; ctx.beginPath(); ctx.arc(p.x, p.y, radius, 0, Math.PI * 2); ctx.fill();
            };
            ctx.strokeStyle = "#252b39"; ctx.lineWidth = 1;
            for (let x = Math.ceil(minX); x <= maxX; x++) {
                const p = project({ x, y: minY }); ctx.beginPath(); ctx.moveTo(p.x, p.y); ctx.lineTo(p.x, p.y + (maxY - minY) * scale); ctx.stroke();
            }
            const centers = new Map(towns.map(t => [String(t.id), project({ x: number(t.chunk?.x) + .5, y: number(t.chunk?.y) + .5 })]));
            ctx.strokeStyle = "#52536d"; ctx.lineWidth = 2;
            for (const road of snapshot.world_map?.routes || []) {
                const from = centers.get(road.from), to = centers.get(road.to);
                if (!from || !to) continue;
                ctx.beginPath(); ctx.moveTo(from.x, from.y); ctx.lineTo(to.x, to.y); ctx.stroke();
            }
            hits = [];
            for (const town of towns) {
                const p = centers.get(String(town.id)), selected = String(town.id) === village;
                dot(p, selected ? 18 : 14, number(town.mood?.safety_score) < 40 ? "#5f3442" : "#273e48");
                ctx.strokeStyle = selected ? "#f4e5a4" : "#617881"; ctx.stroke();
                ctx.fillStyle = "#d9dbea"; ctx.fillText(town.name, p.x - 30, p.y - 20);
                hits.push({ ...p, radius: 21, town: String(town.id) });
            }
            for (const quarry of snapshot.world_map?.quarries || []) {
                const at = point(quarry.location, snapshot.world_map.chunk_size);
                if (!at) continue;
                const p = project(at);
                ctx.fillStyle = quarry.alive ? "#cd7f86" : "#4d4c58";
                ctx.fillRect(p.x - 2, p.y - 2, 4, 4);
            }
            const trail = recorder.trails.get(selectedNpc) || [];
            ctx.strokeStyle = "#f4e5a4"; ctx.lineWidth = 2;
            ctx.beginPath(); trail.forEach((p, i) => { p = project(p); i ? ctx.lineTo(p.x, p.y) : ctx.moveTo(p.x, p.y); }); ctx.stroke();
            for (const npc of snapshot.npcs) {
                const at = point(npc.location, snapshot.world_map?.chunk_size);
                if (!at) continue;
                const p = project(at), selected = String(npc.id) === selectedNpc;
                dot(p, selected ? 5 : 2.8, selected ? "#fff0b6" : colors[npc.profession] || "#ccc");
                if (number(npc.social_seconds) > 0) { ctx.fillStyle = "#fff0b6"; ctx.fillText(npc.social_action === "aid" ? "+" : "✧", p.x + 4, p.y - 4); }
                hits.push({ ...p, radius: selected ? 10 : 6, npc: String(npc.id) });
            }
            const player = point(snapshot.world_map?.player, snapshot.world_map?.chunk_size);
            if (player && player.x >= minX && player.x <= maxX && player.y >= minY && player.y <= maxY) {
                const p = project(player); ctx.fillStyle = "#fff0b6"; ctx.font = "20px sans-serif"; ctx.fillText("★", p.x - 10, p.y + 7);
            }
            const npc = snapshot.npcs.find(n => String(n.id) === selectedNpc);
            const outside = snapshot.npcs.filter(n => { const p = point(n.location, snapshot.world_map?.chunk_size); return p && (p.x < minX || p.x > maxX || p.y < minY || p.y > maxY); }).length;
            text("observation-selection", (npc ? `추적 NPC ${npc.id} · ${npc.profession_label} · ${npc.activity_label} · 체력 ${Math.round(npc.health)} · 물자 ${npc.goods} · 최근 이동 경로 최대 60점` : "주민이나 마을을 클릭해 추적하세요. 마을 선택 시 해당 구역을 확대합니다.") + (outside ? ` · 지도 범위 밖 ${outside}명 (주민 목록에서 확인)` : ""));
        }
        function drawTrend() {
            const { ctx, width, height } = canvas(trend, 220), rows = recorder.samples;
            const town = snapshot.villages.find(t => String(t.id) === village);
            text("trend-heading", town ? town.name : "전체 마을 평균");
            const plot = { x: 30, y: 15, w: width - 50, h: height - 45 };
            ctx.strokeStyle = "#343747"; ctx.fillStyle = "#969aaa";
            for (const value of [0, 50, 100]) {
                const y = plot.y + plot.h * (1 - value / 100); ctx.beginPath(); ctx.moveTo(plot.x, y); ctx.lineTo(plot.x + plot.w, y); ctx.stroke(); ctx.fillText(String(value), 0, y + 4);
            }
            const first = rows[0]?.time || 0, duration = Math.max(1, (rows.at(-1)?.time || first) - first);
            ["safety", "supply", "prosperity"].forEach((key, line) => {
                ctx.strokeStyle = ["#91ceb7", "#e9bb73", "#b6a2ff"][line]; ctx.lineWidth = 2; ctx.beginPath();
                rows.forEach((sample, i) => {
                    const towns = village ? sample.villages.filter(t => t.id === village) : sample.villages;
                    const value = towns.reduce((sum, t) => sum + t[key], 0) / Math.max(1, towns.length);
                    const x = plot.x + (sample.time - first) / duration * plot.w, y = plot.y + (1 - Math.max(0, Math.min(100, value)) / 100) * plot.h;
                    i ? ctx.lineTo(x, y) : ctx.moveTo(x, y);
                    if (rows.length === 1) { ctx.lineTo(x + 2, y); }
                }); ctx.stroke();
            });
            ctx.fillStyle = "#969aaa"; ctx.fillText(`${first.toFixed(0)}초`, plot.x, height - 5); ctx.fillText(`${(rows.at(-1)?.time || 0).toFixed(0)}초`, width - 55, height - 5);
            text("observation-effect", town ? `${town.economy?.condition || "관측 중"} · NPC 물자 기준가 ${town.economy?.npc_supply_price ?? "—"} · ${town.economy?.effect || ""}` : "마을을 선택하면 해당 지역의 생활 환경과 주민 행동에 미치는 영향을 확인할 수 있습니다.");
            text("observation-count", `시점 ${rows.length}/180 · 사건 ${recorder.events.length}/1000`);
            text("observation-pause", snapshot.game?.paused ? "게임 메뉴가 열려 있어 월드 시뮬레이션이 일시정지 중입니다." : recorder.gaps.length ? "연결 공백에 빠진 사건이 있습니다. 관측 기록의 event_gaps에서 범위를 확인하세요." : "게임이 진행되는 동안 기록합니다. 창을 닫으면 이 브라우저의 관측 기록은 사라집니다.");
        }
        function drawCauses() {
            const container = byId("world-causal-feed"), items = recorder.events.filter(e => e.town_change && (!village || e.village_id === village)).slice(-8).reverse();
            container.replaceChildren();
            if (!items.length) { container.textContent = "관측 중 마을의 안정·물자 부족·분쟁·번영 상태가 바뀌면 전후 수치와 관련 사건을 표시합니다."; return; }
            for (const event of items) {
                const change = event.town_change, row = document.createElement("article"); row.className = "causal-entry";
                const title = document.createElement("strong"); title.textContent = event.message;
                const values = document.createElement("p"); values.textContent = `치안 ${Math.round(change.safety_before)} → ${Math.round(change.safety_after)} / 물자 ${Math.round(change.supply_before)} → ${Math.round(change.supply_after)}`;
                const related = recorder.events.find(e => String(e.id) === String(event.source_event_id));
                const cause = document.createElement("small"); cause.textContent = related ? `최근 관련 사건 #${related.id}: ${related.message}` : event.source_event_id ? "관련 사건은 현재 보관 범위 밖입니다." : "주민·재고·최근 사건 재집계 결과 (특정 단일 사건으로 연결하지 않음)";
                row.append(title, values, cause); container.append(row);
            }
        }
        function render(next, selectedVillage, citizen) {
            snapshot = next; village = selectedVillage; selectedNpc = citizen;
            drawMap(); drawTrend(); drawCauses();
        }
        map.addEventListener("click", event => {
            const box = map.getBoundingClientRect(), x = event.clientX - box.left, y = event.clientY - box.top;
            const hit = hits.filter(p => Math.hypot(p.x - x, p.y - y) <= p.radius).sort((a, b) => Math.hypot(a.x - x, a.y - y) - Math.hypot(b.x - x, b.y - y))[0];
            if (hit?.npc) selectNpc(hit.npc); else if (hit?.town) selectVillage(hit.town === village ? "" : hit.town);
        });
        window.addEventListener("resize", () => { if (snapshot) render(snapshot, village, selectedNpc); });
        byId("download-history").addEventListener("click", () => {
            if (!snapshot) return;
            const blob = new Blob([JSON.stringify(recorder.export(snapshot), null, 2)], { type: "application/json" });
            const url = URL.createObjectURL(blob), anchor = document.createElement("a");
            anchor.href = url; anchor.download = `gemdoka-observation-${Date.now()}.json`;
            document.body.append(anchor); anchor.click(); anchor.remove();
            window.setTimeout(() => URL.revokeObjectURL(url), 1000);
        });
        return { render, receive(next) { recorder.receive(next); byId("download-history").disabled = false; } };
    }
    if (typeof module !== "undefined" && module.exports) module.exports = { Recorder, point };
    else root.WorldObservation = { create };
})(typeof window === "undefined" ? globalThis : window);

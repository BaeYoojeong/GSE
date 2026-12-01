"use strict";
const assert = require("node:assert/strict");
const { Recorder, point } = require("../Monitor/observatory.js");

function snapshot(time, ids = [String(time + 1)], session = "one") {
    return { session_id: session, simulation_seconds: time,
        event_window: { oldest_id: ids[0] || "0" },
        events: ids.map(id => ({ id, type: "trade" })),
        villages: [{ id: "0,0", mood: { safety_score: 75 }, economy: { supply_score: 50, prosperity_score: 25 } }],
        npcs: [{ id: "1099511627777", location: { chunk: { x: "2", y: "-1" }, local: { x: time, y: 384 } } }],
        world_map: { chunk_size: 768 } };
}

const record = new Recorder();
record.receive(snapshot(0));
record.receive(snapshot(0));
assert.equal(record.samples.length, 1);
assert.equal(record.events.length, 1);
record.receive(snapshot(0, ["2"]));
assert.equal(record.events.length, 2, "events can arrive while simulation time is paused");
assert.equal(record.samples.length, 1, "paused snapshots must not consume simulation history");
assert.deepEqual(point({ chunk: { x: "-2", y: "1" }, local: { x: 384, y: 192 } }), { x: -1.5, y: 1.25 });
assert.equal(point(null), null);
for (let i = 1; i <= 1200; i++) record.receive(snapshot(i, [String(i + 2)]));
assert.equal(record.samples.length, 180);
assert.equal(record.events.length, 1000);
assert.equal(record.trails.get("1099511627777").length, 60);
record.receive(snapshot(1201, ["1210", "1211"]));
assert.deepEqual(record.gaps.at(-1), { from: "1203", to: "1209", time: 1201 });
record.receive(snapshot(1, ["1"], "two"));
assert.equal(record.samples.length, 1);
assert.equal(record.events.length, 1);
assert.equal(record.gaps.length, 0);
assert.equal(record.trails.get("1099511627777").length, 1);
record.receive(snapshot(2, ["9007199254740993"]));
record.receive(snapshot(3, ["9007199254740994"]));
assert.equal(record.events.at(-1).id, "9007199254740994", "64-bit event identities retain precision");
assert.doesNotThrow(() => JSON.stringify(record.export(snapshot(3))));
record.receive(snapshot(.5, ["1"], "two"));
assert.equal(record.samples.length, 1, "loading an earlier world time resets history");
record.receive({ ...snapshot(1), npcs: [] });
assert.equal(record.trails.size, 0, "removed residents do not leave unbounded trail caches");
console.log("Observatory: bounded history, pause, reconnect gaps, sessions, 64-bit IDs and coordinates passed.");

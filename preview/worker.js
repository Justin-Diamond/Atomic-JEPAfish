// The page supplies a self-contained worker with one JEPAfish instance.
"use strict";
const bundle = /* EMBED_ENGINE */ {};
let engine;
let output = "";
const utf8 = new TextDecoder();
const encode = new TextEncoder();
const view = () => new DataView(engine.memory.buffer);
const noFile = () => 8; // WASI EBADF. The engine gets no filesystem access.
const wasi = {
  environ_get: () => 0,
  environ_sizes_get(count, size) {
    const mem = view();
    mem.setUint32(count, 0, true);
    mem.setUint32(size, 0, true);
    return 0;
  },
  clock_time_get(clock, precision, result) {
    const ms = clock === 0 ? Date.now() : performance.now();
    view().setBigUint64(result, BigInt(Math.floor(ms * 1e6)), true);
    return 0;
  },
  fd_close: noFile,
  fd_prestat_get: noFile,
  fd_prestat_dir_name: noFile,
  fd_read: noFile,
  fd_seek: noFile,
  fd_fdstat_get(fd, ptr) {
    if (fd !== 1 && fd !== 2) return noFile();
    const bytes = new Uint8Array(engine.memory.buffer, ptr, 24);
    bytes.fill(0);
    bytes[0] = 2; // Character device
    return 0;
  },
  fd_write(fd, vectors, count, written) {
    if (fd !== 1 && fd !== 2) return noFile();
    const mem = view();
    let total = 0;
    for (let i = 0; i < count; ++i) {
      const ptr = mem.getUint32(vectors + 8 * i, true);
      const len = mem.getUint32(vectors + 8 * i + 4, true);
      const text = utf8.decode(new Uint8Array(mem.buffer, ptr, len));
      if (fd === 1) output += text;
      total += len;
    }
    mem.setUint32(written, total, true);
    return 0;
  },
  proc_exit(code) { throw Error("JEPAfish stopped with code " + code); },
};

function decode(key, size) {
  const bytes = Uint8Array.from(atob(bundle[key]), ch => ch.charCodeAt(0));
  if (size && bytes.length !== size) throw Error("Unexpected size for " + key);
  return bytes;
}

async function start() {
  const {instance} = await WebAssembly.instantiate(decode("wasm"), {wasi_snapshot_preview1: wasi});
  engine = instance.exports;
  engine._initialize();
  const address = engine.setup(0);
  const memory = new Uint8Array(engine.memory.buffer);
  memory.set(decode("evaluator", 604452), address);
  memory.set(decode("predictor", 198400), engine.predictors());
}

// UCI scores have the point of view of the engine about to play.
function parseInfo(summary) {
  const fields = summary.split(/\s+/);
  const number = key => fields.includes(key) ? Number(fields[fields.indexOf(key) + 1]) : null;
  return {
    depth: number("depth"), seldepth: number("seldepth"), nodes: number("nodes"),
    nps: number("nps"), timeMs: number("time"), score: number("cp"), mate: number("mate"),
    pv: fields.includes("pv") ? fields.slice(fields.indexOf("pv") + 1) : [],
  };
}

function search(moves) {
  if (!Array.isArray(moves) || moves.length > 2500 ||
      moves.some(m => typeof m !== "string" || !/^[a-h][1-8][a-h][1-8][qrbn]?$/.test(m))) {
    throw Error("Invalid move list.");
  }
  const bytes = encode.encode("\n" + moves.join(" ") + "\0");
  if (bytes.length > 16384) throw Error("Position is too long.");
  new Uint8Array(engine.memory.buffer).set(bytes, engine.inputBuffer());
  output = "";
  const error = engine.think(0, 8000, 0, 0);
  if (error) throw Error(error === 4 ? "The game is already over." : "Invalid game history.");
  const lines = output.trim().split(/\r?\n/);
  const summary = lines.findLast(line => line.startsWith("info depth "));
  const telemetry = lines.find(line => line.startsWith("info string jepa "));
  const move = lines.find(line => line.startsWith("bestmove "))?.split(" ")[1];
  if (!summary || !telemetry || !move || move === "0000") throw Error("No legal search result.");
  return { move, info: {
    ...JSON.parse(telemetry.slice("info string jepa ".length)),
    ...parseInfo(summary),
  }};
}

const ready = start();
ready.then(() => self.postMessage({type:"ready"}),
  error => self.postMessage({type:"error", message:error.message}));
self.onmessage = async ({data}) => {
  if (data?.type !== "go") return;
  try {
    await ready;
    const result = search(data.moves);
    self.postMessage({type:"bestmove", id:data.id, ...result,
      hashBytes:engine.hashBytes(), memoryBytes:engine.memory.buffer.byteLength});
  } catch (error) {
    self.postMessage({type:"error", id:data.id, message:error.message});
  }
};

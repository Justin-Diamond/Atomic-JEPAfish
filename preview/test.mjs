// Exercise the built HTML, including its real WebAssembly worker. Node 20+.
// These small DOM stand-ins supply the controls only. No network is available.
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {runInNewContext} from "node:vm";

const html = readFileSync(new URL("../JEPAfish-Atom.html", import.meta.url), "utf8");
assert.doesNotMatch(html, /@@[A-Z]+@@|<script[^>]+src=|fetch\(|<img[^>]+src="(?!data:)/i);
const script = html.match(/<script type="module">([\s\S]*)<\/script>/)[1];
const context = {fillRect() {}, fillText() {}};
const elements = Object.fromEntries([...html.matchAll(/\bid="([^"]+)"/g)].map(([,id]) => [id, {
  style:{}, setAttribute(){}, replaceChildren(){}, append(){}, classList:{toggle(){}}, getContext() { return context; }, focus() {}, addEventListener() {},
  click() { assert.ok(!this.disabled, id + " disabled"); this.onclick(); },
}]));
const document = {createElement:()=>({append(){},setAttribute(){}}),getElementById: id => elements[id], addEventListener() {}};
let worker, ready, reply;
class LocalWorker {
  constructor(blob) {
    worker = this;
    const self = this.self = {postMessage: data => {
      if (data.type === "bestmove") reply = data;
      this.onmessage({data});
    }};
    ready = blob.text().then(src => runInNewContext(src + "\nready;", {
      self, TextEncoder, TextDecoder, performance, atob,
    }));
  }
  postMessage(data) { this.pending = this.self.onmessage({data}); }
}
let recognizer;
class TestRecognition {
  start() { recognizer=this; }
  abort() { this.onend(); }
}
runInNewContext(script, {SpeechRecognition: TestRecognition,document, Worker: LocalWorker, URL: {createObjectURL: b => b}, Blob});
await ready;
const ui = elements;
const propose = phrase => {
  assert.ok(!ui.check.disabled);
  ui.phrase.value = phrase;
  ui.proposal.onsubmit({preventDefault() {}});
};
const start = "You play White.";
assert.equal(ui.moves.textContent, start);
propose("e five");
assert.match(ui.hint.textContent, /No matching legal move/);
propose("knight to f three");
assert.equal(ui.title.textContent, "Confirm Nf3?");
ui.notation.click();
ui.view.click();
ui.back.click();
assert.equal(ui.moves.textContent, start);
propose("e four");
assert.equal(ui.title.textContent, "Confirm e4?");
assert.equal(ui.moves.textContent, start);
ui.major.click();
await worker.pending;
assert.match(ui.title.textContent, /^JEPAfish played /);
assert.match(ui.moves.textContent, /^1\. e4 \S/);
assert.equal(reply.hashBytes, 4 * 1024 * 1024);
assert.ok(reply.memoryBytes <= 8 * 1024 * 1024);
assert.equal(reply.info.nodes, 8000);
assert.equal(reply.info.horizon, 4);
assert.equal(reply.info.predictions, 1);
assert.ok([20,40,60].includes(reply.info.windowCp));
console.log(ui.moves.textContent, reply.info.nodes, "nodes,", reply.memoryBytes, "bytes linear memory");
ui.undo.click();
ui.major.click();
assert.equal(ui.moves.textContent, start);
ui.next.click();
ui.major.click();
ui.major.click();
assert.equal(ui.title.textContent, "Confirm e4?");
ui.back.click();
assert.equal(ui.moves.textContent, start);
console.log("Offline preview smoke test passed.");
const say=text=>{
  ui.mic.click();
  recognizer.onresult({results:[[{transcript:text}]]});
};
say("Knight to Foxtrot three.");
assert.equal(ui.title.textContent,"Confirm Nf3?");
say("notation mode");
assert.equal(ui.title.textContent,"Confirm Nf3?");
say("confirm");
assert.equal(ui.moves.textContent,start);
say("show board");
ui.back.click();
say("castle queenside");
assert.match(ui.hint.textContent,/No matching legal move/);
say("Echo four.");
assert.equal(ui.title.textContent,"Confirm e4?");
ui.back.click();
ui.mic.click();
const stale=recognizer;
ui.mic.click();
stale.onresult({results:[[{transcript:"e four"}]]});
assert.equal(ui.title.textContent,"Your move");
ui.mic.click();
recognizer.onerror({error:"not-allowed"});
assert.match(ui.hint.textContent,/Allow microphone/);
ui.zoom.click();
ui.zoom.click();
console.log("Speech proposals, view commands, cancellation and permission fallback passed.");

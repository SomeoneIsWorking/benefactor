// The browser's lasting storage: files are read before the product starts, and a
// change made while another is being written is written after it.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import test from "node:test";
import vm from "node:vm";

const source = readFileSync(new URL("../platforms/web/saved_files.js", import.meta.url), "utf8");
const nativeSource = readFileSync(new URL("../src/port/user_files.cpp", import.meta.url), "utf8");

function start() {
  const syncs = [];
  const waiting = new Set();
  const errors = [];
  const context = {
    console: { error: (line) => errors.push(line) },
    FS: {
      filesystems: { IDBFS: {} },
      mkdirTree() {},
      mount() {},
      syncfs: (populate, done) => syncs.push({ populate, done }),
    },
    addRunDependency: (name) => waiting.add(name),
    removeRunDependency: (name) => waiting.delete(name),
  };
  context.globalThis = context;
  vm.runInNewContext(source, context);
  for (const step of context.Module.preRun) {
    step();
  }
  return { context, syncs, waiting, errors };
}

test("the product waits for its files, and starts without them if they cannot be read", () => {
  const { syncs, waiting, errors } = start();
  assert.equal(syncs[0].populate, true);
  assert.equal(waiting.size, 1);
  syncs[0].done("blocked");
  assert.equal(waiting.size, 0);
  assert.equal(errors.length, 1);
});

test("changes during a write are written once after it", () => {
  const { context, syncs } = start();
  assert.ok(nativeSource.includes("benefactorWebKeepFiles()"));
  context.benefactorWebKeepFiles();
  context.benefactorWebKeepFiles();
  context.benefactorWebKeepFiles();
  assert.equal(syncs.length, 2);
  syncs[1].done(null);
  assert.equal(syncs.length, 3);
  syncs[2].done(null);
  assert.equal(syncs.length, 3);
});

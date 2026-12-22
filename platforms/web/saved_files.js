/* saved_files.js — keep the player's settings, progress and saved states.
 *
 * The module's filesystem is memory and goes with the page. This puts the
 * product's user-data directory in the browser's IndexedDB: read in before the
 * product starts, and written out when it says a file changed
 * (src/port/user_files.cpp). Nothing leaves the browser. */
(() => {
  "use strict";

  const DIRECTORY = "/home/web_user/.config/benefactor";
  let writing = false;
  let again = false;

  function report(action, error) {
    console.error(`saved files: could not ${action}: ${error}`);
  }

  globalThis.Module = globalThis.Module ?? {};
  Module.preRun = [].concat(Module.preRun ?? [], () => {
    FS.mkdirTree(DIRECTORY);
    FS.mount(FS.filesystems.IDBFS, {}, DIRECTORY);
    addRunDependency("saved-files");
    FS.syncfs(true, (error) => {
      if (error) {
        report("read them", error);
      }
      removeRunDependency("saved-files");
    });
  });

  /* One write at a time; a change made during one is written after it. */
  globalThis.benefactorWebKeepFiles = () => {
    if (writing) {
      again = true;
      return;
    }
    writing = true;
    FS.syncfs(false, (error) => {
      writing = false;
      if (error) {
        report("keep them", error);
      }
      if (again) {
        again = false;
        globalThis.benefactorWebKeepFiles();
      }
    });
  };
})();

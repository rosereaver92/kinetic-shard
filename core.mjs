// A closed WASI host. No filesystem, timers, or imports beyond libc diagnostics.
export async function createArena(bytes) {
  const decode = new TextDecoder();
  let w;
  const wasi = {
    fd_close() {
      return 8;
    }, // EBADF
    fd_seek(fd) {
      return fd === 1 || fd === 2 ? 70 : 8;
    },
    poll_oneoff() {
      return 58;
    }, // ENOTSUP for blocking waits
    fd_write(fd, ptr, count, written) {
      if (fd !== 1 && fd !== 2) return 8;
      const mem = new DataView(w.memory.buffer);
      let text = "",
        size = 0;
      for (let i = 0; i < count; ++i) {
        const addr = mem.getUint32(ptr + 8 * i, true),
          len = mem.getUint32(ptr + 8 * i + 4, true);
        text += decode.decode(new Uint8Array(mem.buffer, addr, len));
        size += len;
      }
      mem.setUint32(written, size, true);
      if (fd === 2) console.error(text);
      else console.log(text);
      return 0;
    },
  };
  const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi });
  w = instance.exports;
  w._initialize();
  return {
    w,
    read() {
      const p = w.state();
      return new Float32Array(w.memory.buffer, p, 42);
    },
    message() {
      const p = w.notice(),
        b = new Uint8Array(w.memory.buffer);
      return decode.decode(b.subarray(p, b.indexOf(0, p)));
    },
  };
}

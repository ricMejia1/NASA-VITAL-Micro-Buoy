import { MAX_LINE_LENGTH } from './protocol.js';

export function serialSupported() {
  return typeof navigator !== 'undefined' && 'serial' in navigator && window.isSecureContext;
}

export async function openSerial(onLine, onError, onClose) {
  if (!serialSupported()) throw new Error('USB Serial requires a supported browser on localhost or HTTPS.');
  const port = await navigator.serial.requestPort();
  await port.open({ baudRate: 115200 });
  let reader;
  let closed = false;
  const decoder = new TextDecoder();

  const done = (async () => {
    let buffer = '';
    try {
      while (!closed && port.readable) {
        reader = port.readable.getReader();
        try {
          while (!closed) {
            const { value, done: ended } = await reader.read();
            if (ended) break;
            buffer += decoder.decode(value, { stream: true });
            if (buffer.length > MAX_LINE_LENGTH * 2 && !buffer.includes('\n')) {
              buffer = '';
              onError(new Error('Serial line exceeded size limit'));
              continue;
            }
            let index;
            while ((index = buffer.indexOf('\n')) >= 0) {
              const line = buffer.slice(0, index).trim();
              buffer = buffer.slice(index + 1);
              if (line) onLine(line);
            }
          }
        } finally {
          reader.releaseLock();
          reader = null;
        }
        break;
      }
    } catch (error) {
      if (!closed) onError(error);
    } finally {
      closed = true;
      try { await port.close(); } catch { /* Device may already be gone. */ }
      onClose();
    }
  })();

  return {
    close: async () => {
      closed = true;
      if (reader) {
        try { await reader.cancel(); } catch { /* Reader may already be closed. */ }
      }
      await done;
    },
  };
}

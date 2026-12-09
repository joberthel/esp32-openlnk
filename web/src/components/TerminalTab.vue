<template>
  <div class="space-y-4">
    <BaseCard title="Remote Serial Terminal (RS-232)">
      <template #headerAction>
        <div class="flex items-center gap-2 text-xs">
          <span
            aria-hidden="true"
            class="h-2 w-2 rounded-full"
            :class="connected ? 'bg-sky-400 shadow-[0_0_8px_#38bdf8]' : 'bg-slate-500'"
          />
          <span class="font-mono text-slate-300">
            {{ connected ? `Connected @ ${baud} bps` : 'Disconnected' }}
          </span>
        </div>
      </template>

      <!-- Controls -->
      <div class="flex flex-wrap items-center gap-2">
        <label class="flex items-center gap-2 text-xs font-medium text-slate-400">
          <span>Baud</span>
          <select
            v-model.number="baud"
            :disabled="toggling"
            class="rounded-lg border border-slate-700 bg-slate-950 px-2.5 py-1.5 font-mono text-xs text-slate-100 focus:border-amber-500 focus:outline-none"
            @change="onBaudChange"
          >
            <option :value="1200">1200</option>
            <option :value="2400">2400</option>
            <option :value="4800">4800</option>
            <option :value="9600">9600</option>
            <option :value="19200">19200</option>
            <option :value="38400">38400</option>
            <option :value="57600">57600</option>
            <option :value="115200">115200</option>
          </select>
        </label>

        <BaseButton
          v-if="!connected"
          variant="primary"
          size="sm"
          :loading="toggling"
          loading-label="Connecting..."
          @click="connect"
        >
          Connect Terminal
        </BaseButton>
        <BaseButton
          v-else
          variant="danger"
          size="sm"
          :loading="toggling"
          loading-label="Disconnecting..."
          @click="disconnect"
        >
          Disconnect (Resume OpenLNK)
        </BaseButton>

        <div class="flex flex-wrap items-center gap-1.5 sm:ml-auto">
          <BaseButton size="sm" :disabled="!connected" @click="sendControl(0x03)">
            Ctrl+C
          </BaseButton>
          <BaseButton size="sm" :disabled="!connected" @click="sendBytes(new Uint8Array([0x0d]))">
            Enter
          </BaseButton>
          <BaseButton
            size="sm"
            :class="localEcho ? 'border-amber-500/70 text-amber-300' : ''"
            @click="localEcho = !localEcho"
          >
            Echo: {{ localEcho ? 'On' : 'Off' }}
          </BaseButton>
          <BaseButton size="sm" @click="clearScreen">
            Clear
          </BaseButton>
        </div>
      </div>

      <!-- DOS CTTY hint when disconnected -->
      <div
        v-if="!connected"
        class="mt-3 rounded-lg border border-slate-800 bg-slate-950/80 px-3 py-2.5 text-xs text-slate-300"
      >
        <p class="font-medium text-slate-200">How to use with DOS:</p>
        <ol class="mt-1 list-inside list-decimal space-y-0.5 text-slate-400">
          <li>
            Click <strong class="text-slate-200">Connect Terminal</strong> (temporarily pauses the OpenLNK drive server).
          </li>
          <li>
            On your DOS PC, run <code class="rounded bg-slate-900 px-1 py-0.5 font-mono text-amber-300">MODE COM1:9600,N,8,1</code> (match baud) and then <code class="rounded bg-slate-900 px-1 py-0.5 font-mono text-amber-300">CTTY COM1</code>.
          </li>
          <li>
            To return control to the DOS keyboard/screen, run <code class="rounded bg-slate-900 px-1 py-0.5 font-mono text-amber-300">CTTY CON</code>, then click <strong class="text-slate-200">Disconnect</strong>.
          </li>
        </ol>
      </div>

      <!-- Terminal Viewport -->
      <div
        ref="screenEl"
        tabindex="0"
        role="textbox"
        aria-label="DOS serial terminal"
        aria-multiline="true"
        class="mt-3 h-80 overflow-y-auto rounded-lg border border-slate-800 bg-slate-950 p-3 font-mono text-xs leading-snug text-emerald-300 select-text focus:border-amber-500 focus:outline-none sm:h-96 sm:text-[13px]"
        @keydown="onTerminalKeyDown"
        @paste="onTerminalPaste"
      >
        <div
          v-for="(line, idx) in lines"
          :key="idx"
          class="min-h-[1.15em] whitespace-pre-wrap break-all"
        >
          <template v-if="idx === cursorRow">
            <span>{{ line.slice(0, cursorCol) }}</span><span
              class="inline-block min-w-[0.6em] bg-emerald-400/80 text-slate-950"
              :class="connected ? 'animate-pulse' : 'opacity-40'"
            >{{ line[cursorCol] || ' ' }}</span><span>{{ line.slice(cursorCol + 1) }}</span>
          </template>
          <template v-else>{{ line }}</template>
        </div>
      </div>

      <!-- Mobile / Line Input Bar -->
      <form class="mt-2.5 flex gap-2" @submit.prevent="sendCommandLine">
        <input
          v-model="commandLine"
          type="text"
          :disabled="!connected"
          placeholder="Type command & press Enter (or click terminal above for raw keys)..."
          class="min-w-0 flex-1 rounded-lg border border-slate-700 bg-slate-950 px-3 py-1.5 font-mono text-xs text-slate-100 placeholder-slate-500 focus:border-amber-500 focus:outline-none disabled:opacity-50"
        />
        <BaseButton type="submit" variant="primary" size="sm" :disabled="!connected">
          Send
        </BaseButton>
      </form>

      <!-- Footer stats -->
      <div class="mt-2 flex flex-wrap items-center justify-between gap-2 font-mono text-[11px] text-slate-400">
        <span>RX: {{ rxBytes }} B · TX: {{ txBytes }} B</span>
        <span>Click terminal area for direct keystrokes (Ctrl+C, Backspace, Tab, Arrows)</span>
      </div>
    </BaseCard>
  </div>
</template>

<script setup lang="ts">
import { nextTick, onMounted, onUnmounted, ref, watch } from 'vue';
import BaseButton from './ui/BaseButton.vue';
import BaseCard from './ui/BaseCard.vue';
import { apiJson, type SystemStatus, type TerminalReadResult } from '../api';

const props = defineProps<{
  status: SystemStatus | null;
}>();

const emit = defineEmits<{
  toast: [msg: string];
  refresh: [];
}>();

// CP437 0x80..0xFF -> Unicode lookup for authentic DOS box-drawing & symbols
const CP437_HIGH =
  'ÇüéâäàåçêëèïîìÄÅÉæÆôöòûùÿÖÜ¢£¥₧ƒáíóúñÑªº¿⌐¬½¼¡«»' +
  '░▒▓│┤╡╢╖╕╣║╗╝╜╛┐└┴┬├─┼╞╟╚╔╩╦╠═╬╧' +
  '╨╤╥╙╘╒╓╫╪┘┌█▄▌▐▀αßΓπΣσµτΦΘΩδ∞φε∩' +
  '≡±≥≤⌠⌡÷≈°∙·√ⁿ²■ ';

const MAX_SCROLLBACK = 500;

const connected = ref(false);
const toggling = ref(false);
const baud = ref(9600);
const localEcho = ref(false);
const rxBytes = ref(0);
const txBytes = ref(0);
const commandLine = ref('');

const lines = ref<string[]>(['']);
const cursorRow = ref(0);
const cursorCol = ref(0);
const screenEl = ref<HTMLDivElement | null>(null);

let pollTimer: number | undefined;
let polling = false;
let escState: 'none' | 'esc' | 'csi' = 'none';
let csiBuf = '';

// Sequential TX queue so rapid keystrokes never arrive out of order
const txQueue: Uint8Array[] = [];
let txBusy = false;

function bytesToBase64(bytes: Uint8Array): string {
  let bin = '';
  for (let i = 0; i < bytes.length; i++) {
    bin += String.fromCharCode(bytes[i]);
  }
  return btoa(bin);
}

function base64ToBytes(b64: string): Uint8Array {
  const bin = atob(b64);
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) {
    out[i] = bin.charCodeAt(i);
  }
  return out;
}

function scrollToBottom() {
  nextTick(() => {
    if (screenEl.value) {
      screenEl.value.scrollTop = screenEl.value.scrollHeight;
    }
  });
}

function ensureRow(row: number) {
  while (lines.value.length <= row) {
    lines.value.push('');
  }
  if (lines.value.length > MAX_SCROLLBACK) {
    const drop = lines.value.length - MAX_SCROLLBACK;
    lines.value.splice(0, drop);
    cursorRow.value = Math.max(0, cursorRow.value - drop);
  }
}

function putCharAtCursor(ch: string) {
  ensureRow(cursorRow.value);
  let line = lines.value[cursorRow.value];
  if (cursorCol.value > line.length) {
    line = line + ' '.repeat(cursorCol.value - line.length);
  }
  lines.value[cursorRow.value] =
    line.slice(0, cursorCol.value) + ch + line.slice(cursorCol.value + 1);
  cursorCol.value++;
}

function handleCsi(seq: string, finalChar: string) {
  const params = seq.length ? seq.split(';').map((p) => parseInt(p, 10) || 0) : [];
  if (finalChar === 'J') {
    const mode = params[0] ?? 0;
    if (mode === 2 || mode === 3) {
      lines.value = [''];
      cursorRow.value = 0;
      cursorCol.value = 0;
    } else if (mode === 0) {
      ensureRow(cursorRow.value);
      lines.value[cursorRow.value] = lines.value[cursorRow.value].slice(0, cursorCol.value);
      lines.value.splice(cursorRow.value + 1);
    }
  } else if (finalChar === 'K') {
    ensureRow(cursorRow.value);
    const mode = params[0] ?? 0;
    if (mode === 0) {
      lines.value[cursorRow.value] = lines.value[cursorRow.value].slice(0, cursorCol.value);
    } else if (mode === 2) {
      lines.value[cursorRow.value] = '';
    }
  } else if (finalChar === 'H' || finalChar === 'f') {
    const r = Math.max(0, (params[0] || 1) - 1);
    const c = Math.max(0, (params[1] || 1) - 1);
    cursorRow.value = Math.min(r, Math.max(0, lines.value.length - 1));
    cursorCol.value = c;
  } else if (finalChar === 'A') {
    cursorRow.value = Math.max(0, cursorRow.value - (params[0] || 1));
  } else if (finalChar === 'B') {
    cursorRow.value += params[0] || 1;
    ensureRow(cursorRow.value);
  } else if (finalChar === 'C') {
    cursorCol.value += params[0] || 1;
  } else if (finalChar === 'D') {
    cursorCol.value = Math.max(0, cursorCol.value - (params[0] || 1));
  }
}

function appendBytes(bytes: Uint8Array) {
  for (let i = 0; i < bytes.length; i++) {
    const b = bytes[i];
    if (escState === 'esc') {
      if (b === 0x5b) {
        escState = 'csi';
        csiBuf = '';
      } else {
        escState = 'none';
      }
      continue;
    }
    if (escState === 'csi') {
      if (b >= 0x40 && b <= 0x7e) {
        handleCsi(csiBuf, String.fromCharCode(b));
        escState = 'none';
        csiBuf = '';
      } else if (csiBuf.length < 24) {
        csiBuf += String.fromCharCode(b);
      } else {
        escState = 'none';
        csiBuf = '';
      }
      continue;
    }

    if (b === 0x1b) {
      escState = 'esc';
    } else if (b === 0x0d) {
      cursorCol.value = 0;
    } else if (b === 0x0a) {
      cursorRow.value++;
      ensureRow(cursorRow.value);
    } else if (b === 0x08) {
      if (cursorCol.value > 0) {
        cursorCol.value--;
      }
    } else if (b === 0x09) {
      const nextTab = (Math.floor(cursorCol.value / 8) + 1) * 8;
      cursorCol.value = nextTab;
    } else if (b >= 0x20 && b <= 0x7e) {
      putCharAtCursor(String.fromCharCode(b));
    } else if (b >= 0x80) {
      putCharAtCursor(CP437_HIGH[b - 0x80] || '?');
    }
  }
  scrollToBottom();
}

function clearScreen() {
  lines.value = [''];
  cursorRow.value = 0;
  cursorCol.value = 0;
  escState = 'none';
  csiBuf = '';
}

async function flushTxQueue() {
  if (txBusy) return;
  txBusy = true;
  try {
    while (txQueue.length > 0 && connected.value) {
      // Coalesce queued chunks up to 256 bytes
      let total = 0;
      const chunks: Uint8Array[] = [];
      while (txQueue.length > 0 && total + txQueue[0].length <= 256) {
        const c = txQueue.shift()!;
        chunks.push(c);
        total += c.length;
      }
      if (chunks.length === 0) {
        chunks.push(txQueue.shift()!);
        total = chunks[0].length;
      }
      const merged = new Uint8Array(total);
      let off = 0;
      for (const c of chunks) {
        merged.set(c, off);
        off += c.length;
      }
      await apiJson('/api/terminal/write', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ data: bytesToBase64(merged) }),
      });
    }
  } catch (e) {
    emit('toast', `Serial write error: ${(e as Error).message}`);
  } finally {
    txBusy = false;
  }
}

function sendBytes(bytes: Uint8Array) {
  if (!connected.value || bytes.length === 0) return;
  if (localEcho.value) {
    appendBytes(bytes);
  }
  txQueue.push(bytes);
  void flushTxQueue();
}

function sendText(text: string) {
  const buf = new Uint8Array(text.length);
  for (let i = 0; i < text.length; i++) {
    buf[i] = text.charCodeAt(i) & 0xff;
  }
  sendBytes(buf);
}

function sendControl(code: number) {
  sendBytes(new Uint8Array([code]));
  screenEl.value?.focus();
}

function sendCommandLine() {
  if (!connected.value) return;
  sendText(commandLine.value + '\r');
  commandLine.value = '';
}

function onTerminalKeyDown(e: KeyboardEvent) {
  if (!connected.value) return;

  // Allow Ctrl+C copy when text is selected, otherwise send ETX (0x03)
  if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'c') {
    const sel = window.getSelection()?.toString();
    if (sel && sel.length > 0) return;
    e.preventDefault();
    sendControl(0x03);
    return;
  }

  // Allow Ctrl+V / Cmd+V to trigger paste event
  if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'v') {
    return;
  }

  if (e.ctrlKey && e.key.length === 1) {
    const upper = e.key.toUpperCase().charCodeAt(0);
    if (upper >= 65 && upper <= 90) {
      e.preventDefault();
      sendControl(upper - 64);
      return;
    }
  }

  if (e.metaKey || e.altKey) return;

  switch (e.key) {
    case 'Enter':
      e.preventDefault();
      sendBytes(new Uint8Array([0x0d]));
      break;
    case 'Backspace':
      e.preventDefault();
      sendBytes(new Uint8Array([0x08]));
      break;
    case 'Tab':
      e.preventDefault();
      sendBytes(new Uint8Array([0x09]));
      break;
    case 'Escape':
      e.preventDefault();
      sendBytes(new Uint8Array([0x1b]));
      break;
    case 'ArrowUp':
      e.preventDefault();
      sendText('\x1b[A');
      break;
    case 'ArrowDown':
      e.preventDefault();
      sendText('\x1b[B');
      break;
    case 'ArrowRight':
      e.preventDefault();
      sendText('\x1b[C');
      break;
    case 'ArrowLeft':
      e.preventDefault();
      sendText('\x1b[D');
      break;
    default:
      if (e.key.length === 1) {
        e.preventDefault();
        sendText(e.key);
      }
      break;
  }
}

function onTerminalPaste(e: ClipboardEvent) {
  if (!connected.value) return;
  const text = e.clipboardData?.getData('text');
  if (!text) return;
  e.preventDefault();
  const normalized = text.replace(/\r?\n/g, '\r');
  // Pace larger pastes in 24-byte slices so DOS UART doesn't drop characters
  for (let i = 0; i < normalized.length; i += 24) {
    const slice = normalized.slice(i, i + 24);
    window.setTimeout(() => sendText(slice), (i / 24) * 30);
  }
}

function stopPolling() {
  polling = false;
  clearTimeout(pollTimer);
  pollTimer = undefined;
}

async function pollOnce() {
  if (!polling || !connected.value) return;
  let hadData = false;
  try {
    const res = await apiJson<TerminalReadResult>('/api/terminal/read');
    if (!res.active) {
      connected.value = false;
      stopPolling();
      emit('refresh');
      return;
    }
    rxBytes.value = res.rx_bytes;
    txBytes.value = res.tx_bytes;
    if (res.data && res.data.length > 0) {
      appendBytes(base64ToBytes(res.data));
      hadData = true;
    }
  } catch {
    // ignore transient poll hiccup
  }
  if (polling && connected.value) {
    pollTimer = window.setTimeout(pollOnce, hadData ? 10 : 75);
  }
}

function startPolling() {
  stopPolling();
  polling = true;
  void pollOnce();
}

async function connect() {
  if (toggling.value) return;
  toggling.value = true;
  try {
    await apiJson('/api/terminal/start', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ baud: baud.value }),
    });
    connected.value = true;
    rxBytes.value = 0;
    txBytes.value = 0;
    startPolling();
    emit('refresh');
    nextTick(() => screenEl.value?.focus());
  } catch (e) {
    emit('toast', `Failed to start terminal: ${(e as Error).message}`);
  } finally {
    toggling.value = false;
  }
}

async function disconnect() {
  if (toggling.value) return;
  toggling.value = true;
  stopPolling();
  try {
    await apiJson('/api/terminal/stop', { method: 'POST' });
    connected.value = false;
    emit('refresh');
  } catch (e) {
    emit('toast', `Failed to stop terminal: ${(e as Error).message}`);
  } finally {
    toggling.value = false;
  }
}

async function onBaudChange() {
  if (!connected.value) return;
  try {
    await apiJson('/api/terminal/baud', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ baud: baud.value }),
    });
    emit('toast', `Terminal baud set to ${baud.value} bps`);
    emit('refresh');
  } catch (e) {
    emit('toast', `Baud change failed: ${(e as Error).message}`);
  }
}

watch(
  () => props.status?.openlnk.terminal_mode,
  (active) => {
    if (active && !connected.value) {
      connected.value = true;
      if (props.status?.openlnk.current_baud) {
        baud.value = props.status.openlnk.current_baud;
      }
      startPolling();
    } else if (active === false && connected.value) {
      connected.value = false;
      stopPolling();
    }
  },
);

onMounted(() => {
  if (props.status?.openlnk.terminal_mode) {
    connected.value = true;
    baud.value = props.status.openlnk.current_baud || 9600;
    startPolling();
  }
});

onUnmounted(() => {
  stopPolling();
});
</script>

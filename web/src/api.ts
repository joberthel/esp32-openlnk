export interface StatusEvent {
  t: number;
  msg: string;
}

export interface SystemStatus {
  fw_version: string;
  uptime_ms: number;
  heap_free: number;
  wifi: {
    mode: 'sta' | 'ap' | 'off';
    ssid: string;
    ip: string;
    rssi: number;
    hostname: string;
  };
  sd: {
    backend: 'sd' | 'flash' | 'none';
    health: 'ready' | 'not_fat16' | 'no_card';
    card_present: boolean;
    fat16_ready: boolean;
    read_only: boolean;
    card_bytes: number;
    total_bytes: number;
    free_bytes: number;
    label: string;
    filesystem: string;
    drive_letter: string;
  };
  openlnk: {
    running: boolean;
    paused: boolean;
    terminal_mode: boolean;
    link_state: number;
    current_baud: number;
    max_baud: number;
    frames_rx_ok: number;
    frames_rx_err: number;
    frames_tx_ok: number;
    keepalives_ok: number;
    baud_switches: number;
    terminal_rx_bytes?: number;
    terminal_tx_bytes?: number;
    events: StatusEvent[];
  };
  ota: {
    auto_update: boolean;
    updating: boolean;
    checked: boolean;
    ok: boolean;
    update_available: boolean;
    latest_version: string;
    asset_url: string;
    asset_size: number;
    error: string;
  };
}

export interface AppSettings {
  wifi_ssid: string;
  wifi_pass_set: boolean;
  hostname: string;
  max_baud: number;
  echo_pacing: boolean;
  idle_disconnect_ms: number;
  read_only: boolean;
  drive_letter: string;
  volume_label: string;
  auto_update: boolean;
  github_repo: string;
}

export interface FileEntry {
  name: string;
  is_dir: boolean;
  size: number;
}

export interface WifiNetwork {
  ssid: string;
  rssi: number;
  enc: boolean;
}

export interface OtaCheckResult {
  ok: boolean;
  update_available: boolean;
  current_version: string;
  latest_version: string;
  asset_url: string;
  release_url: string;
  asset_size: number;
  error: string;
}

export interface TerminalReadResult {
  active: boolean;
  baud: number;
  rx_bytes: number;
  tx_bytes: number;
  data: string;
}

export async function apiJson<T>(url: string, init?: RequestInit): Promise<T> {
  const res = await fetch(url, init);
  const data = await res.json().catch(() => ({}));
  if (!res.ok) {
    throw new Error((data as { error?: string }).error || `HTTP ${res.status}`);
  }
  return data as T;
}

export function uploadWithProgress(
  url: string,
  fieldName: string,
  file: File,
  onProgress: (pct: number) => void,
): Promise<void> {
  return new Promise((resolve, reject) => {
    const xhr = new XMLHttpRequest();
    const form = new FormData();
    form.append(fieldName, file, file.name);
    xhr.open('POST', url);
    xhr.upload.onprogress = (e) => {
      if (e.lengthComputable) {
        onProgress(Math.round((e.loaded * 100) / e.total));
      }
    };
    xhr.onload = () => {
      if (xhr.status >= 200 && xhr.status < 300) {
        resolve();
      } else {
        let msg = `HTTP ${xhr.status}`;
        try {
          msg = (JSON.parse(xhr.responseText) as { error?: string }).error || msg;
        } catch {
          // ignore
        }
        reject(new Error(msg));
      }
    };
    xhr.onerror = () => reject(new Error('Network error'));
    xhr.send(form);
  });
}

export function formatBytes(bytes: number | null | undefined): string {
  if (bytes == null) return '-';
  if (bytes < 1024) return `${bytes} B`;
  if (bytes < 1048576) return `${(bytes / 1024).toFixed(1)} KB`;
  if (bytes < 1073741824) return `${(bytes / 1048576).toFixed(2)} MB`;
  return `${(bytes / 1073741824).toFixed(2)} GB`;
}

/** Plain byte count with thousands separators, like a DOS DIR listing. */
export function formatCount(n: number): string {
  return n.toLocaleString('en-US');
}

export function formatUptime(ms: number): string {
  const s = Math.floor(ms / 1000);
  const h = Math.floor(s / 3600);
  const m = Math.floor((s % 3600) / 60);
  const r = s % 60;
  if (h > 0) return `${h}h ${m}m`;
  if (m > 0) return `${m}m ${r}s`;
  return `${r}s`;
}

/**
 * Live-normalizes user input to valid DOS 8.3 characters and length limits,
 * matching the firmware's `normalizeDosName` rules.
 */
export function normalizeDosInput(raw: string, allowDot = true): string {
  const upper = raw.toUpperCase();
  const isValid = (ch: string): boolean => /^[A-Z0-9_\-$~!#%&()@^]$/.test(ch);

  if (!allowDot) {
    let base = '';
    for (const ch of upper) {
      if (isValid(ch) && base.length < 8) {
        base += ch;
      }
    }
    return base;
  }

  let base = '';
  let ext = '';
  let seenDot = false;
  for (const ch of upper) {
    if (ch === '.') {
      if (!seenDot && base.length > 0) {
        seenDot = true;
      }
      continue;
    }
    if (!isValid(ch)) continue;
    if (!seenDot) {
      if (base.length < 8) base += ch;
    } else if (ext.length < 3) {
      ext += ch;
    }
  }
  return seenDot ? `${base}.${ext}` : base;
}

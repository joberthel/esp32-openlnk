<template>
  <div class="space-y-4">
    <BaseCard title="Live Status (RS-232 / OpenLNK)">
      <div class="grid grid-cols-2 gap-3 sm:grid-cols-4">
        <StatCard label="DOS Link" :value="linkLabel" />
        <StatCard
          label="Baud Rate"
          :value="`${status?.opensvr.current_baud || 9600} / ${status?.opensvr.max_baud || 115200}`"
        />
        <StatCard
          label="Frames RX / TX"
          :value="`${status?.opensvr.frames_rx_ok || 0} / ${status?.opensvr.frames_tx_ok || 0}`"
        />
        <StatCard
          label="Keepalives / Err"
          :value="`${status?.opensvr.keepalives_ok || 0} / ${status?.opensvr.frames_rx_err || 0}`"
        />
      </div>
    </BaseCard>

    <BaseCard title="Connection & Drive Settings">
      <div class="grid gap-4 sm:grid-cols-2">
        <label class="block text-xs font-medium text-slate-400">
          Max Baud Rate
          <select
            v-model.number="form.max_baud"
            class="mt-1.5 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 text-sm text-slate-100 focus:border-amber-500 focus:outline-none"
          >
            <option :value="1200">1200 bps</option>
            <option :value="2400">2400 bps</option>
            <option :value="4800">4800 bps</option>
            <option :value="9600">9600 bps (8250 XT)</option>
            <option :value="19200">19200 bps</option>
            <option :value="38400">38400 bps</option>
            <option :value="57600">57600 bps</option>
            <option :value="115200">115200 bps (16550A)</option>
          </select>
        </label>

        <label class="block text-xs font-medium text-slate-400">
          Idle Disconnect Timeout (ms, 0 = off)
          <input
            v-model.number="form.idle_disconnect_ms"
            type="number"
            min="0"
            max="600000"
            step="500"
            class="mt-1.5 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 text-sm text-slate-100 focus:border-amber-500 focus:outline-none"
          />
        </label>

        <label class="block text-xs font-medium text-slate-400">
          Server Drive Letter
          <select
            v-model="form.drive_letter"
            class="mt-1.5 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 text-sm text-slate-100 focus:border-amber-500 focus:outline-none"
          >
            <option v-for="l in driveLetters" :key="l" :value="l">{{ l }}:</option>
          </select>
        </label>

        <label class="block text-xs font-medium text-slate-400">
          Volume Label (max 11 chars, A-Z / 0-9)
          <input
            v-model="form.volume_label"
            type="text"
            maxlength="11"
            placeholder="OPENSVR"
            class="mt-1.5 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 font-mono text-sm text-slate-100 uppercase focus:border-amber-500 focus:outline-none"
          />
        </label>
      </div>

      <div class="mt-4 space-y-3 border-t border-slate-800 pt-4">
        <ToggleSwitch
          v-model="form.echo_pacing"
          label="Enable Echo Pacing"
          description="Recommended for 3-wire RS-232 null-modem cables"
        />
        <ToggleSwitch
          v-model="form.read_only"
          label="Write-Protect for DOS (Read-Only)"
          description="Blocks writes from the DOS PC (returns DOS Write Protect error)"
        />
      </div>

      <div class="mt-5 flex flex-wrap gap-2">
        <BaseButton variant="primary" :loading="saving" loading-label="Saving..." @click="save">
          Save &amp; Apply
        </BaseButton>
        <BaseButton variant="danger" @click="formatConfirmOpen = true">
          {{ status?.sd.backend === 'flash' ? 'Format Internal Flash (FAT12)' : 'Format SD as FAT16' }}
        </BaseButton>
      </div>
    </BaseCard>

    <BaseCard title="Event Log">
      <div
        role="log"
        aria-live="polite"
        aria-label="OpenLNK event log"
        tabindex="0"
        class="max-h-56 overflow-y-auto rounded-lg border border-slate-800 bg-slate-950 p-3 font-mono text-xs text-slate-300"
      >
        <div v-if="!eventsReversed.length" class="text-slate-400">No events yet</div>
        <div
          v-for="(ev, idx) in eventsReversed"
          :key="idx"
          class="border-b border-slate-900 py-1 last:border-none"
        >
          <span class="text-slate-400">[{{ formatUptime(ev.t) }}]</span> {{ ev.msg }}
        </div>
      </div>
    </BaseCard>

    <FormatStorageDialog
      :open="formatConfirmOpen"
      :is-flash="status?.sd.backend === 'flash'"
      :card-bytes="status?.sd.card_bytes"
      @confirm="runFormat"
      @cancel="formatConfirmOpen = false"
    />
  </div>
</template>

<script setup lang="ts">
import { computed, reactive, ref, watch } from 'vue';
import BaseButton from './ui/BaseButton.vue';
import BaseCard from './ui/BaseCard.vue';
import StatCard from './ui/StatCard.vue';
import ToggleSwitch from './ui/ToggleSwitch.vue';
import FormatStorageDialog from './FormatStorageDialog.vue';
import { apiJson, formatUptime, type AppSettings, type SystemStatus } from '../api';

const props = defineProps<{
  status: SystemStatus | null;
  settings: AppSettings | null;
}>();

const emit = defineEmits<{
  toast: [msg: string];
  refresh: [];
  reloadSettings: [];
}>();

const driveLetters = Array.from({ length: 26 }, (_, i) => String.fromCharCode(65 + i));
const formatConfirmOpen = ref(false);
const saving = ref(false);

const form = reactive({
  max_baud: 115200,
  idle_disconnect_ms: 3000,
  drive_letter: 'C',
  volume_label: 'OPENSVR',
  echo_pacing: true,
  read_only: false,
});

watch(
  () => props.settings,
  (s) => {
    if (!s) return;
    form.max_baud = s.max_baud;
    form.idle_disconnect_ms = s.idle_disconnect_ms;
    form.drive_letter = s.drive_letter;
    form.volume_label = s.volume_label;
    form.echo_pacing = s.echo_pacing;
    form.read_only = s.read_only;
  },
  { immediate: true },
);

const linkLabel = computed(() => {
  if (props.status?.opensvr.paused) return 'Paused (OTA)';
  if (props.status?.opensvr.terminal_mode) return 'Terminal Mode';
  const ls = props.status?.opensvr.link_state ?? 0;
  return ['Waiting for DOS', 'Syncing...', 'Connected'][ls] || 'Unknown';
});

const eventsReversed = computed(() => {
  return [...(props.status?.opensvr.events || [])].reverse();
});

async function save() {
  if (saving.value) return;
  saving.value = true;
  try {
    await apiJson('/api/settings', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(form),
    });
    emit('toast', 'OpenLNK & drive settings saved');
    emit('reloadSettings');
    emit('refresh');
  } catch (e) {
    emit('toast', `Error: ${(e as Error).message}`);
  } finally {
    saving.value = false;
  }
}

async function runFormat(sizeMb: number) {
  formatConfirmOpen.value = false;
  emit('toast', 'Formatting drive...');
  try {
    await apiJson('/api/sd/format', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        confirm: true,
        label: form.volume_label || 'OPENSVR',
        size_mb: sizeMb,
      }),
    });
    emit('toast', 'Drive formatted successfully');
    emit('refresh');
  } catch (e) {
    emit('toast', `Format failed: ${(e as Error).message}`);
  }
}
</script>

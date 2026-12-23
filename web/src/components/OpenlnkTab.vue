<template>
  <div class="flex flex-col gap-8">
    <div class="flex flex-wrap gap-8">
      <BaseCard title="Link status" class="flex-[1_1_300px]">
        <div class="rows">
          <StatRow label="DOS PC" :value="linkLabel" />
          <StatRow
            label="Speed"
            :value="`${status?.openlnk.current_baud || 9600} / ${status?.openlnk.max_baud || 115200} bps`"
          />
          <StatRow label="Frames received" :value="formatCount(status?.openlnk.frames_rx_ok || 0)" />
          <StatRow label="Frames sent" :value="formatCount(status?.openlnk.frames_tx_ok || 0)" />
          <StatRow label="Keepalives" :value="formatCount(status?.openlnk.keepalives_ok || 0)" />
          <StatRow label="Receive errors" :value="formatCount(status?.openlnk.frames_rx_err || 0)" />
        </div>
      </BaseCard>

      <BaseCard title="Event log" tone="black" class="flex-[1_1_300px]">
        <div
          role="log"
          aria-live="polite"
          aria-label="OpenLNK event log"
          tabindex="0"
          class="flex max-h-56 flex-col gap-2 overflow-y-auto"
        >
          <div v-if="!eventsReversed.length">No events yet</div>
          <div v-for="(ev, idx) in eventsReversed" :key="idx">
            <span class="hl">[{{ formatUptime(ev.t) }}]</span> {{ ev.msg }}
          </div>
        </div>
      </BaseCard>
    </div>

    <BaseCard title="Drive settings">
      <div class="fields">
        <div class="fld">
          <label :for="ids.drive">Drive letter</label>
          <select :id="ids.drive" v-model="form.drive_letter" class="inp sel">
            <option v-for="l in driveLetters" :key="l" :value="l">{{ l }}:</option>
          </select>
        </div>

        <div class="fld">
          <label :for="ids.label">Volume label</label>
          <input
            :id="ids.label"
            v-model="form.volume_label"
            type="text"
            maxlength="11"
            placeholder="OPENLNK"
            class="inp uppercase"
          />
          <span class="fld-hint">Up to 11 characters, A-Z and 0-9</span>
        </div>

        <div class="fld">
          <label :for="ids.baud">Fastest speed</label>
          <select :id="ids.baud" v-model.number="form.max_baud" class="inp sel">
            <option :value="1200">1200 bps</option>
            <option :value="2400">2400 bps</option>
            <option :value="4800">4800 bps</option>
            <option :value="9600">9600 bps (8250 XT)</option>
            <option :value="19200">19200 bps</option>
            <option :value="38400">38400 bps</option>
            <option :value="57600">57600 bps</option>
            <option :value="115200">115200 bps (16550A)</option>
          </select>
        </div>

        <div class="fld">
          <label :for="ids.idle">Disconnect when idle, in ms</label>
          <input
            :id="ids.idle"
            v-model.number="form.idle_disconnect_ms"
            type="number"
            min="0"
            max="600000"
            step="500"
            class="inp"
          />
          <span class="fld-hint">0 turns this off</span>
        </div>
      </div>

      <ToggleSwitch
        v-model="form.echo_pacing"
        label="Echo pacing"
        description="Recommended for 3-wire RS-232 null-modem cables"
      />
      <ToggleSwitch
        v-model="form.read_only"
        label="Write-protect for DOS"
        description="The DOS PC can read files but not change them (DOS write protect error)"
      />

      <div class="btn-row">
        <BaseButton variant="primary" :loading="saving" loading-label="Saving..." @click="save">
          Save &amp; Apply
        </BaseButton>
        <BaseButton variant="danger" @click="formatConfirmOpen = true">
          {{ status?.sd.backend === 'flash' ? 'Format Internal Flash (FAT12)' : 'Format SD as FAT16' }}
        </BaseButton>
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
import { computed, reactive, ref, useId, watch } from 'vue';
import BaseButton from './ui/BaseButton.vue';
import BaseCard from './ui/BaseCard.vue';
import StatRow from './ui/StatRow.vue';
import ToggleSwitch from './ui/ToggleSwitch.vue';
import FormatStorageDialog from './FormatStorageDialog.vue';
import { apiJson, formatCount, formatUptime, type AppSettings, type SystemStatus } from '../api';

const props = defineProps<{
  status: SystemStatus | null;
  settings: AppSettings | null;
}>();

const emit = defineEmits<{
  toast: [msg: string];
  refresh: [];
  reloadSettings: [];
}>();

const uid = useId();
const ids = { drive: `${uid}-drive`, label: `${uid}-label`, baud: `${uid}-baud`, idle: `${uid}-idle` };
const driveLetters = Array.from({ length: 26 }, (_, i) => String.fromCharCode(65 + i));
const formatConfirmOpen = ref(false);
const saving = ref(false);

const form = reactive({
  max_baud: 115200,
  idle_disconnect_ms: 3000,
  drive_letter: 'C',
  volume_label: 'OPENLNK',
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
  if (props.status?.openlnk.paused) return 'Paused (OTA)';
  if (props.status?.openlnk.terminal_mode) return 'Terminal Mode';
  const ls = props.status?.openlnk.link_state ?? 0;
  return ['Waiting for DOS', 'Syncing...', 'Connected'][ls] || 'Unknown';
});

const eventsReversed = computed(() => {
  return [...(props.status?.openlnk.events || [])].reverse();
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
        label: form.volume_label || 'OPENLNK',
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

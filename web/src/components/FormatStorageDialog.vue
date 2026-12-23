<template>
  <DialogShell
    :open="open"
    :title="isFlash ? 'Format Internal Flash (FAT12)' : 'Format SD Card (FAT16)'"
    description="WARNING: All files on the active drive will be permanently erased."
    @cancel="$emit('cancel')"
  >
    <div v-if="!isFlash" class="fld">
      <label :for="selectId">Partition size</label>
      <select :id="selectId" v-model.number="selectedMb" class="inp sel">
        <option v-for="opt in availablePresets" :key="opt.value" :value="opt.value">
          {{ opt.label }}
        </option>
      </select>
      <p class="fld-hint m-0">
        Smaller partitions have a smaller FAT table, making MS-DOS DIR much faster over serial.
      </p>
    </div>

    <template #actions>
      <BaseButton @click="$emit('cancel')">Cancel</BaseButton>
      <BaseButton variant="danger" @click="confirmFormat">Format Now</BaseButton>
    </template>
  </DialogShell>
</template>

<script setup lang="ts">
import { computed, ref, useId, watch } from 'vue';
import BaseButton from './ui/BaseButton.vue';
import DialogShell from './ui/DialogShell.vue';

const props = defineProps<{
  open: boolean;
  isFlash: boolean;
  cardBytes?: number;
}>();

const emit = defineEmits<{
  confirm: [sizeMb: number];
  cancel: [];
}>();

const selectId = useId();
const selectedMb = ref(256);

const allPresets = [
  { value: 64, label: '64 MB (Fastest DOS DIR)' },
  { value: 128, label: '128 MB (Fast DOS DIR)' },
  { value: 256, label: '256 MB (Recommended - fast DOS DIR)' },
  { value: 512, label: '512 MB' },
  { value: 1024, label: '1 GB (1024 MB)' },
  { value: 2046, label: '2 GB (Max MS-DOS FAT16 - slower first DIR)' },
];

const availablePresets = computed(() => {
  const bytes = props.cardBytes;
  if (!bytes || bytes <= 0) return allPresets;
  const filtered = allPresets.filter((p) => p.value * 1024 * 1024 <= bytes);
  return filtered.length > 0 ? filtered : [{ value: 0, label: 'Maximum available (<= 2 GB)' }];
});

watch(
  () => props.open,
  (isOpen) => {
    if (!isOpen || props.isFlash) return;
    const opts = availablePresets.value;
    const hasDefault = opts.some((p) => p.value === 256);
    selectedMb.value = hasDefault ? 256 : opts[opts.length - 1].value;
  },
);

function confirmFormat() {
  emit('confirm', props.isFlash ? 0 : selectedMb.value);
}
</script>

<template>
  <TransitionRoot :show="open" as="template">
    <Dialog @close="$emit('cancel')" class="relative z-50">
      <TransitionChild
        as="template"
        enter="duration-150 ease-out"
        enter-from="opacity-0"
        enter-to="opacity-100"
        leave="duration-100 ease-in"
        leave-from="opacity-100"
        leave-to="opacity-0"
      >
        <div class="fixed inset-0 bg-black/70 backdrop-blur-xs" aria-hidden="true" />
      </TransitionChild>

      <div class="fixed inset-0 flex items-center justify-center p-4">
        <TransitionChild
          as="template"
          enter="duration-150 ease-out"
          enter-from="opacity-0 scale-95"
          enter-to="opacity-100 scale-100"
          leave="duration-100 ease-in"
          leave-from="opacity-100 scale-100"
          leave-to="opacity-0 scale-95"
        >
          <DialogPanel class="w-full max-w-md rounded-xl border border-slate-700 bg-slate-900 p-5 shadow-2xl">
            <DialogTitle class="text-base font-semibold text-slate-100">
              {{ isFlash ? 'Format Internal Flash (FAT12)' : 'Format SD Card (FAT16)' }}
            </DialogTitle>
            <DialogDescription class="mt-2 text-sm text-rose-300">
              WARNING: All files on the active drive will be permanently erased.
            </DialogDescription>

            <div v-if="!isFlash" class="mt-4">
              <label :for="selectId" class="block text-xs font-medium text-slate-400">
                Partition Size
                <select
                  :id="selectId"
                  v-model.number="selectedMb"
                  class="mt-1.5 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 text-sm text-slate-100 focus:border-amber-500 focus:outline-none"
                >
                  <option v-for="opt in availablePresets" :key="opt.value" :value="opt.value">
                    {{ opt.label }}
                  </option>
                </select>
              </label>
              <p class="mt-1.5 text-xs text-slate-400">
                Smaller partitions have a smaller FAT table, making MS-DOS <code class="font-mono text-slate-300">DIR</code> much faster over serial.
              </p>
            </div>

            <div class="mt-5 flex justify-end gap-2">
              <BaseButton @click="$emit('cancel')">Cancel</BaseButton>
              <BaseButton variant="danger" @click="confirmFormat">
                Format Now
              </BaseButton>
            </div>
          </DialogPanel>
        </TransitionChild>
      </div>
    </Dialog>
  </TransitionRoot>
</template>

<script setup lang="ts">
import { computed, ref, useId, watch } from 'vue';
import { Dialog, DialogDescription, DialogPanel, DialogTitle, TransitionChild, TransitionRoot } from '@headlessui/vue';
import BaseButton from './ui/BaseButton.vue';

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
  { value: 256, label: '256 MB (Recommended — fast DOS DIR)' },
  { value: 512, label: '512 MB' },
  { value: 1024, label: '1 GB (1024 MB)' },
  { value: 2046, label: '2 GB (Max MS-DOS FAT16 — slower first DIR)' },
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

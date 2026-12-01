<template>
  <div>
    <div
      role="button"
      tabindex="0"
      :aria-label="ariaLabel"
      class="cursor-pointer rounded-xl border-2 border-dashed p-4 text-center transition sm:p-6"
      :class="dragging ? 'border-amber-400 bg-amber-500/10' : 'border-slate-700 bg-slate-950/50 hover:border-slate-600'"
      @click="inputEl?.click()"
      @keydown.enter.prevent="inputEl?.click()"
      @keydown.space.prevent="inputEl?.click()"
      @dragenter.prevent="dragging = true"
      @dragover.prevent="dragging = true"
      @dragleave.prevent="dragging = false"
      @drop.prevent="onDrop"
    >
      <ArrowUpTrayIcon aria-hidden="true" class="mx-auto mb-2 h-7 w-7 text-amber-400/80" />
      <p class="text-sm text-slate-200">
        <span class="font-semibold text-amber-400">{{ cta }}</span> or click to select
      </p>
      <p v-if="hint" class="mt-1 text-xs text-slate-400">{{ hint }}</p>
      <input
        ref="inputEl"
        type="file"
        :accept="accept"
        :multiple="multiple"
        class="hidden"
        @change="onPick"
      />
    </div>

    <div v-if="progress?.active" class="mt-3 space-y-1.5">
      <div class="flex justify-between text-xs text-slate-400">
        <span>{{ progress.label }}</span>
        <span class="font-mono">{{ progress.pct }}%</span>
      </div>
      <div
        role="progressbar"
        :aria-valuenow="progress.pct"
        aria-valuemin="0"
        aria-valuemax="100"
        :aria-label="progress.label"
        class="h-2 overflow-hidden rounded-full border border-slate-800 bg-slate-950"
      >
        <div class="h-full bg-amber-500 transition-all duration-150" :style="{ width: `${progress.pct}%` }" />
      </div>
    </div>
  </div>
</template>

<script setup lang="ts">
import { ref } from 'vue';
import { ArrowUpTrayIcon } from '@heroicons/vue/24/outline';

defineProps<{
  cta: string;
  hint?: string;
  accept?: string;
  multiple?: boolean;
  ariaLabel: string;
  progress?: {
    active: boolean;
    label: string;
    pct: number;
  };
}>();

const emit = defineEmits<{
  select: [files: FileList];
}>();

const dragging = ref(false);
const inputEl = ref<HTMLInputElement | null>(null);

function onDrop(e: DragEvent) {
  dragging.value = false;
  if (e.dataTransfer?.files.length) {
    emit('select', e.dataTransfer.files);
  }
}

function onPick(e: Event) {
  const el = e.target as HTMLInputElement;
  if (el.files?.length) {
    emit('select', el.files);
  }
  el.value = '';
}
</script>

<template>
  <div
    :role="tone === 'err' ? 'alert' : 'status'"
    class="flex flex-wrap items-center justify-between gap-3 rounded-xl border px-4 py-3 text-sm"
    :class="toneClasses"
  >
    <div><slot /></div>
    <div v-if="$slots.action" class="shrink-0">
      <slot name="action" />
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed } from 'vue';

const props = withDefaults(
  defineProps<{
    tone?: 'ok' | 'warn' | 'err';
  }>(),
  { tone: 'ok' },
);

const toneClasses = computed(() => {
  if (props.tone === 'err') return 'border-rose-500/40 bg-rose-500/10 text-rose-200';
  if (props.tone === 'warn') return 'border-amber-500/40 bg-amber-500/10 text-amber-200';
  return 'border-emerald-500/30 bg-emerald-500/10 text-emerald-200';
});
</script>

<template>
  <div class="rounded-lg border border-slate-800 bg-slate-950/70 p-3">
    <div class="text-[11px] font-semibold uppercase tracking-wider text-slate-400">{{ label }}</div>
    <div class="mt-1 font-mono text-sm font-bold text-slate-100">{{ value }}</div>
  </div>
</template>

<script setup lang="ts">
defineProps<{
  label: string;
  value: string;
}>();
</script>

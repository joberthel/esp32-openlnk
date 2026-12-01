<template>
  <a v-if="href" :href="href" :class="classes">
    <slot />
  </a>
  <button v-else type="button" :disabled="disabled || loading" :class="classes">
    <template v-if="loading && loadingLabel">{{ loadingLabel }}</template>
    <slot v-else />
  </button>
</template>

<script setup lang="ts">
import { computed } from 'vue';

const props = withDefaults(
  defineProps<{
    variant?: 'primary' | 'secondary' | 'danger' | 'success';
    size?: 'sm' | 'md';
    disabled?: boolean;
    loading?: boolean;
    loadingLabel?: string;
    href?: string;
  }>(),
  {
    variant: 'secondary',
    size: 'md',
    disabled: false,
    loading: false,
  },
);

const classes = computed(() => {
  const base =
    'inline-flex items-center justify-center gap-1.5 rounded-lg font-semibold transition disabled:opacity-50';
  const sz = props.size === 'sm' ? 'px-2.5 py-1 text-xs' : 'px-4 py-2 text-sm';
  const v: Record<string, string> = {
    primary: 'bg-amber-500 text-slate-950 hover:bg-amber-400',
    secondary: 'border border-slate-700 bg-slate-800 text-slate-200 hover:bg-slate-700',
    danger: 'border border-rose-500/40 bg-rose-500/10 text-rose-300 hover:bg-rose-500/20',
    success: 'bg-emerald-500 text-slate-950 hover:bg-emerald-400',
  };
  return `${base} ${sz} ${v[props.variant]}`;
});
</script>

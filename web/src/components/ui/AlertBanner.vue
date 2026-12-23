<template>
  <div :role="tone === 'err' ? 'alert' : 'status'" class="alert" :class="toneClass">
    <div>
      <span class="alert-label">{{ label || defaultLabel }}</span><slot />
    </div>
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
    label?: string;
  }>(),
  { tone: 'ok' },
);

const toneClass = computed(() => (props.tone === 'err' ? 'alert-err' : props.tone === 'warn' ? 'alert-warn' : ''));
const defaultLabel = computed(() => (props.tone === 'err' ? 'ERROR' : props.tone === 'warn' ? 'WARNING' : 'OK'));
</script>

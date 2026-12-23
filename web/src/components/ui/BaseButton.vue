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
    disabled?: boolean;
    loading?: boolean;
    loadingLabel?: string;
    href?: string;
  }>(),
  {
    variant: 'secondary',
    disabled: false,
    loading: false,
  },
);

const classes = computed(() => {
  if (props.variant === 'danger') return 'btn btn-red';
  if (props.variant === 'primary' || props.variant === 'success') return 'btn btn-green';
  return 'btn';
});
</script>

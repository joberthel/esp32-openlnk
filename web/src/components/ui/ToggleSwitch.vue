<template>
  <SwitchGroup as="div" class="flex items-center justify-between gap-4">
    <SwitchLabel class="flex min-w-0 cursor-pointer flex-col gap-1">
      <span>{{ label }}</span>
      <span v-if="description" class="fld-hint">{{ description }}</span>
    </SwitchLabel>
    <Switch :modelValue="modelValue" class="tog" @update:modelValue="$emit('update:modelValue', $event)">
      <span class="tog-knob" aria-hidden="true">{{ modelValue ? 'ON' : 'OFF' }}</span>
    </Switch>
  </SwitchGroup>
</template>

<script setup lang="ts">
import { Switch, SwitchGroup, SwitchLabel } from '@headlessui/vue';

defineProps<{
  modelValue: boolean;
  label: string;
  description?: string;
}>();

defineEmits<{
  'update:modelValue': [value: boolean];
}>();
</script>

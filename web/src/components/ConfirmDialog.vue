<template>
  <DialogShell :open="open" :title="title" :description="message" @cancel="$emit('cancel')">
    <template #actions>
      <BaseButton @click="$emit('cancel')">Cancel</BaseButton>
      <BaseButton :variant="danger ? 'danger' : 'primary'" @click="$emit('confirm')">
        {{ confirmLabel }}
      </BaseButton>
    </template>
  </DialogShell>
</template>

<script setup lang="ts">
import BaseButton from './ui/BaseButton.vue';
import DialogShell from './ui/DialogShell.vue';

defineProps<{
  open: boolean;
  title: string;
  message: string;
  confirmLabel?: string;
  danger?: boolean;
}>();

defineEmits<{
  confirm: [];
  cancel: [];
}>();
</script>

<template>
  <CardCollapsable id="position-lock" :title="$t('positionLock.title')">
    <template #icon>
      <Icon
        v-if="positionLock.locked"
        icon="fa-solid fa-lock"
        style="color: var(--alert-color)"
      ></Icon>
      <Icon v-else icon="fa-solid fa-lock-open"></Icon>
    </template>
    <div class="flex-vst gap-one">
      <p>{{ $t('positionLock.dscr') }}</p>
      <div class="flex-csp gap-one">
        <b>{{ $t(positionLock.locked ? 'positionLock.locked' : 'positionLock.unlocked') }}</b>
        <ToggleSwitch
          :key="switchKey"
          :toggle="positionLock.locked"
          :disabled="positionLock.locked && settingsStore.isLockedByElse"
          @toggle="toggleLock"
        >
          <template #on>
            <Icon icon="fa-solid fa-lock switch-lbl"></Icon>
          </template>
          <template #off>
            <Icon icon="fa-solid fa-lock-open switch-lbl"></Icon>
          </template>
        </ToggleSwitch>
      </div>
      <p v-if="!positionLock.saved" class="not-saved">{{ $t('positionLock.notSaved') }}</p>
    </div>
  </CardCollapsable>
</template>

<script setup>
import CardCollapsable from '@/components/CardCollapsable.vue';
import ToggleSwitch from '@/components/ToggleSwitch.vue';

import { ref } from 'vue';
import { useI18n } from 'vue-i18n';
import { useSettingsStore } from '@/stores/settings';

const { t } = useI18n();
const settingsStore = useSettingsStore();
const positionLock = settingsStore.positionLock;

// The browser flips the switch on its own, also if the release is cancelled or the
// message gets lost. Render it anew, so it always shows the controller's state.
const switchKey = ref(0);

// Releasing needs a confirmation, locking doesn't
function toggleLock() {
  switchKey.value++;
  if (!positionLock.locked) {
    settingsStore.setPositionLock(true);
  } else if (confirm(t('positionLock.releaseConfirm'))) {
    settingsStore.setPositionLock(false);
  }
}
</script>

<style lang="scss" scoped>
.switch-lbl {
  margin-left: 0.6em;
}

.not-saved {
  color: var(--alert-color);
}
</style>

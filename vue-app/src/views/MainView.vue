<template>
  <main class="gap-one">
    <Compass
      :isInteractive="true"
      :hasFavorites="uiStore.ui.hasFavoritesDots"
      :hasCardinals="uiStore.ui.hasCardinalLabels"
      :hasDegrees="uiStore.ui.hasDegreeLabels"
      :hasCorners="true"
      :hasBox="uiStore.ui.hasBox"
    ></Compass>
    <aside class="flex-vst gap-one">
      <template v-if="authStore.canRotate">
        <ManualRotation></ManualRotation>
        <SpeedControl></SpeedControl>
        <ElevationControl v-if="settingsStore.hasElevation"></ElevationControl>
        <PositionLock></PositionLock>
        <Lock></Lock>
        <Favorites></Favorites>
      </template>
      <template v-else>
        <ElevationControl v-if="settingsStore.hasElevation" :interactive="false"></ElevationControl>
        <p class="view-only border-box flex-cl gap-half">
          <Icon icon="fa-solid fa-eye"></Icon>
          <span>{{ $t('auth.viewOnly', { user: authStore.auth.user }) }}</span>
        </p>
      </template>
    </aside>
  </main>
</template>

<script setup>
import Compass from '@/components/Compass.vue';
import SpeedControl from '@/components/SpeedControl.vue';
import ManualRotation from '@/components/ManualRotation.vue';
import Favorites from '@/components/Favorites.vue';
import Lock from '@/components/Lock.vue';
import PositionLock from '@/components/PositionLock.vue';
import ElevationControl from '@/components/ElevationControl.vue';

import { onBeforeMount } from 'vue';
import { useUIStore } from '@/stores/ui';
import { useAuthStore } from '@/stores/auth';
import { useSettingsStore } from '@/stores/settings';

const uiStore = useUIStore();
const authStore = useAuthStore();
const settingsStore = useSettingsStore();

onBeforeMount(() => {
  uiStore.enableHeaderLinks();
});
</script>

<style lang="scss" scoped>
.view-only {
  padding: 1em;
  border-radius: $content-radius;
  background-color: var(--content-color-0);
}

main {
  display: grid;
  align-items: start;
  grid-template-columns: minmax(0, 2fr) minmax(0, 1.5fr);

  @include large {
    grid-template-columns: repeat(2, minmax(0, 2fr));
  }

  @include medium {
    display: flex;
    align-items: stretch;
    flex-direction: column;
  }
}
</style>

<template>
    <div class="flex-vst gap-one">
        <h2 class="medium hide-m flex-self-start">{{ $t('settings.functions') }}</h2>
        <KeyboardShortcuts></KeyboardShortcuts>
        <UseOverlap></UseOverlap>
        <RotationRange v-if="authStore.isAdmin"></RotationRange>
        <UseSmoothSpeed></UseSmoothSpeed>
        <ReverseDelay v-if="authStore.isAdmin"></ReverseDelay>
        <UsePWM v-if="authStore.isAdmin"></UsePWM>
        <UseScreen v-if="authStore.isAdmin && settingsStore.settings.hasScreen"></UseScreen>
        <ResetLock></ResetLock>

        <!-- Optional elevation rotor, its settings only while it is enabled -->
        <ElevationSettings v-if="authStore.isAdmin"></ElevationSettings>
        <template v-if="authStore.isAdmin && settingsStore.hasElevation">
            <RotationRange axis="el"></RotationRange>
            <ReverseDelay axis="el"></ReverseDelay>
            <UsePWM axis="el"></UsePWM>
        </template>
    </div>
</template>

<script setup>
import KeyboardShortcuts from '@/components/settings/KeyboardShortcuts.vue';
import UseOverlap from '@/components/settings/UseOverlap.vue';
import RotationRange from '@/components/settings/RotationRange.vue';
import UseSmoothSpeed from '@/components/settings/UseSmoothSpeed.vue';
import UsePWM from '@/components/settings/UsePWM.vue';
import ReverseDelay from '@/components/settings/ReverseDelay.vue';
import UseScreen from '@/components/settings/UseScreen.vue';
import ResetLock from '@/components/settings/ResetLock.vue';
import ElevationSettings from '@/components/settings/ElevationSettings.vue';

import { useSettingsStore } from '@/stores/settings';
import { useAuthStore } from '@/stores/auth';
const settingsStore = useSettingsStore();
const authStore = useAuthStore();
</script>

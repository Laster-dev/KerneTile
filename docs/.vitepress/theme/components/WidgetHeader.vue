<script setup lang="ts">
import { withBase } from 'vitepress'

defineProps<{
  category: string
  header: string
  renderNode?: string
  styleInterface?: string
  since?: string
}>()
</script>

<template>
  <div class="kt-widget-meta">
    <div class="kt-meta-cell">
      <span class="kt-meta-label">所属分类</span>
      <div class="kt-meta-value">
        <span>{{ category }}</span>
        <span v-if="since" class="kt-meta-pill">{{ since }}</span>
      </div>
    </div>
    <div class="kt-meta-cell">
      <span class="kt-meta-label">包含头文件</span>
      <div class="kt-meta-value">
        <code>{{ header }}</code>
      </div>
    </div>
    <div v-if="renderNode" class="kt-meta-cell">
      <span class="kt-meta-label">渲染节点</span>
      <div class="kt-meta-value">
        <code>{{ renderNode }}</code>
      </div>
    </div>
    <div v-if="styleInterface" class="kt-meta-cell">
      <span class="kt-meta-label">可插拔样式接口</span>
      <div class="kt-meta-value">
        <a :href="withBase('/guides/styling/pluggable-styles')" class="kt-meta-link">
          <code>{{ styleInterface }}</code>
        </a>
      </div>
    </div>
  </div>
</template>

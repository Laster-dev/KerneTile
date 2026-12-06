import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import DocCardGrid from './components/DocCardGrid.vue'
import WidgetHeader from './components/WidgetHeader.vue'
import RelatedLinks from './components/RelatedLinks.vue'
import './custom.css'

export default {
  extends: DefaultTheme,
  enhanceApp({ app }) {
    app.component('DocCardGrid', DocCardGrid)
    app.component('WidgetHeader', WidgetHeader)
    app.component('RelatedLinks', RelatedLinks)
  }
} satisfies Theme

import react from '@vitejs/plugin-react'
import { defineConfig } from 'vite'

// https://vite.dev/config/
export default defineConfig({
  plugins: [react()],
  server: {
    // Forward /api/* to the C++ Server's HTTP API (Config::HttpPort) during development (no CORS needed).
    proxy: {
      '/api': 'http://localhost:8081',
    },
  },
})

import { defineConfig } from 'vitest/config';
import baseConfig from './vitest.config.ts';

// Runs only the firmware fixture generator: `npm run fixture:firmware`.
export default defineConfig({
    resolve: baseConfig.resolve,
    test: {
        environment: 'node',
        include:     ['scripts/**/*.fixture.ts'],
    },
});

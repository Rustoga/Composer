/** @type {import('next').NextConfig} */
const nextConfig = {
  env: {
    ADMIN_SECRET: process.env.ADMIN_SECRET,
    GITHUB_TOKEN: process.env.GITHUB_TOKEN,
    NEXT_PUBLIC_ADMIN_SECRET: process.env.NEXT_PUBLIC_ADMIN_SECRET,
  },
  output: 'export',
  images: { unoptimized: true },
  typescript: {
    ignoreBuildErrors: true,
  },
  pageExtensions: ['tsx'],
}

module.exports = nextConfig
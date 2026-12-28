export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname === '/api/health') {
      return Response.json({
        ok: true,
        cBinary: false,
        traceExists: true,
        engine: 'cloudflare-static-mirror',
      });
    }
    return env.ASSETS.fetch(request);
  },
};

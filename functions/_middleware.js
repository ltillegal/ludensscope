// The canonical host is ludensscope.com. The pages.dev address and the www alias
// stay alive only as permanent redirects so search engines see one address, not
// two: every page, canonical link, og:url and sitemap entry says the apex.
const CANONICAL_HOST = "ludensscope.com";
const REDIRECT_HOSTS = new Set(["ludensscope.pages.dev", "www.ludensscope.com"]);

export async function onRequest(context) {
  const url = new URL(context.request.url);

  if (REDIRECT_HOSTS.has(url.hostname)) {
    const target = `https://${CANONICAL_HOST}${url.pathname}${url.search}`;
    return Response.redirect(target, 301);
  }

  return context.next();
}

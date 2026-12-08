/* LudensScope presentation site — shared behaviour for both languages. */

/* Sticky header state */
const header = document.getElementById("header");
const onScroll = () => {
  if (!header) return;
  header.classList.toggle("scrolled", window.scrollY > 10);
};
window.addEventListener("scroll", onScroll, { passive: true });
onScroll();

/* Mobile navigation */
const nav = document.getElementById("nav");
const menuToggle = document.getElementById("menu-toggle");
if (menuToggle && nav) {
  menuToggle.addEventListener("click", () => {
    const open = nav.classList.toggle("open");
    menuToggle.setAttribute("aria-expanded", open ? "true" : "false");
  });
  nav.querySelectorAll("a").forEach((a) => {
    a.addEventListener("click", () => {
      nav.classList.remove("open");
      menuToggle.setAttribute("aria-expanded", "false");
    });
  });
}

/* Scroll reveal */
const revealEls = document.querySelectorAll(".reveal");
if ("IntersectionObserver" in window) {
  const observer = new IntersectionObserver((entries) => {
    entries.forEach((entry) => {
      if (entry.isIntersecting) {
        entry.target.classList.add("visible");
        observer.unobserve(entry.target);
      }
    });
  }, { threshold: 0.12, rootMargin: "0px 0px -40px 0px" });

  revealEls.forEach((el) => observer.observe(el));
} else {
  revealEls.forEach((el) => el.classList.add("visible"));
}

/* Theme screenshots: click a palette to swap the preview */
const themePicker = document.querySelector("[data-theme-picker]");
const themeShot = document.getElementById("theme-shot");
if (themePicker && themeShot) {
  const buttons = Array.from(themePicker.querySelectorAll("button[data-shot]"));
  const loaded = new Set();
  let swapToken = 0;

  const preload = (src) => {
    if (!src || loaded.has(src)) return;
    loaded.add(src);
    new Image().src = src;
  };

  const select = (btn) => {
    const src = btn.dataset.shot;
    if (!src || themeShot.getAttribute("src") === src) return;

    buttons.forEach((b) => b.setAttribute("aria-pressed", String(b === btn)));

    const token = ++swapToken;
    themeShot.classList.add("is-swapping");
    window.setTimeout(() => {
      if (token !== swapToken) return;
      themeShot.src = src;
      const prefix = themeShot.dataset.altPrefix || "";
      themeShot.alt = (prefix + " " + (btn.dataset.name || "")).trim();
      requestAnimationFrame(() => {
        requestAnimationFrame(() => themeShot.classList.remove("is-swapping"));
      });
    }, 120);
  };

  buttons.forEach((btn) => {
    btn.addEventListener("mouseenter", () => preload(btn.dataset.shot), { once: true });
    btn.addEventListener("focus", () => preload(btn.dataset.shot), { once: true });
    btn.addEventListener("click", () => select(btn));
  });

  // Warm the remaining shots once the section is close to the viewport.
  const themeSection = themePicker.closest("section") || themePicker;
  if ("IntersectionObserver" in window) {
    const warm = new IntersectionObserver((entries) => {
      entries.forEach((entry) => {
        if (!entry.isIntersecting) return;
        buttons.forEach((btn) => preload(btn.dataset.shot));
        warm.disconnect();
      });
    }, { rootMargin: "300px" });
    warm.observe(themeSection);
  }
}

/* Latest release version (graceful fallback to the static string) */
const releaseApi = "https://api.github.com/repos/ltillegal/ludensscope/releases/latest";
fetch(releaseApi, { headers: { Accept: "application/vnd.github+json" } })
  .then((res) => (res.ok ? res.json() : null))
  .then((data) => {
    if (!data || !data.tag_name) return;
    const tag = String(data.tag_name);
    document.querySelectorAll(".js-version").forEach((el) => { el.textContent = tag; });
  })
  .catch(() => {});

/* Seasonal snowfall: December and January only, and never for reduced motion */
(() => {
  const month = new Date().getMonth();
  if (month !== 11 && month !== 0) return;
  if (!window.matchMedia || window.matchMedia("(prefers-reduced-motion: reduce)").matches) return;

  const canvas = document.createElement("canvas");
  canvas.className = "snow";
  canvas.setAttribute("aria-hidden", "true");
  document.body.appendChild(canvas);

  const ctx = canvas.getContext("2d");
  if (!ctx) return;

  let w = 0, h = 0, flakes = [], frame = 0, running = false;

  const spawn = (anywhere) => ({
    x: Math.random() * w,
    y: anywhere ? Math.random() * h : -8,
    r: 0.7 + Math.random() * 1.8,
    vy: 0.14 + Math.random() * 0.4,
    vx: -0.12 + Math.random() * 0.24,
    a: 0.22 + Math.random() * 0.38,
    phase: Math.random() * Math.PI * 2,
    wob: 0.004 + Math.random() * 0.009,
  });

  const resize = () => {
    // one device pixel per CSS pixel: the flakes are a few pixels wide, so a
    // retina backing store would only cost fill rate
    const dpr = 1;
    w = window.innerWidth;
    h = window.innerHeight;
    canvas.width = Math.round(w * dpr);
    canvas.height = Math.round(h * dpr);
    canvas.style.width = w + "px";
    canvas.style.height = h + "px";
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    const count = Math.round(Math.min(110, Math.max(30, w / 14)));
    flakes = Array.from({ length: count }, () => spawn(true));
  };

  const tick = () => {
    ctx.clearRect(0, 0, w, h);
    for (const f of flakes) {
      f.phase += f.wob;
      f.x += f.vx + Math.sin(f.phase) * 0.3;
      f.y += f.vy;
      if (f.y > h + 6 || f.x < -12 || f.x > w + 12) Object.assign(f, spawn(false));
      ctx.beginPath();
      ctx.arc(f.x, f.y, f.r, 0, Math.PI * 2);
      ctx.fillStyle = `rgba(224,243,250,${f.a.toFixed(3)})`;
      ctx.fill();
    }
    frame = requestAnimationFrame(tick);
  };

  const start = () => {
    if (running) return;
    running = true;
    frame = requestAnimationFrame(tick);
  };

  const stop = () => {
    running = false;
    cancelAnimationFrame(frame);
  };

  resize();
  start();

  let resizeTimer = 0;
  window.addEventListener("resize", () => {
    clearTimeout(resizeTimer);
    resizeTimer = setTimeout(resize, 200);
  });
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) stop();
    else start();
  });
})();

/* The theme loop ships in two sizes: 848 px (about 800 KB) and 480 px for
   phones (about 270 KB). The right one is attached here so a narrow screen
   never downloads the desktop file; without JS the poster still shows. */
(() => {
  const video = document.querySelector("video[data-webm]");
  if (!video) return;

  const narrow = window.matchMedia("(max-width: 760px)").matches;
  const saveData = navigator.connection && navigator.connection.saveData;
  const src = narrow || saveData ? video.dataset.mobile : null;

  if (src) {
    const source = document.createElement("source");
    source.src = src;
    source.type = "video/mp4";
    video.appendChild(source);
  } else {
    // MP4 first: at this length it encodes smaller than VP9 (800 KB vs 1 MB).
    const mp4 = document.createElement("source");
    mp4.src = video.dataset.mp4;
    mp4.type = "video/mp4";
    video.appendChild(mp4);

    const webm = document.createElement("source");
    webm.src = video.dataset.webm;
    webm.type = "video/webm";
    video.appendChild(webm);
  }

  video.load();
  const started = video.play();
  if (started && started.catch) started.catch(() => {});
})();

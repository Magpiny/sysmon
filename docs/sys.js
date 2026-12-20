(() => {
  // Responsive mobile menu toggle
  const navToggle = document.getElementById("navToggle");
  const navLinks = document.getElementById("navLinks");
  if (navToggle && navLinks) {
    navToggle.addEventListener("click", () => {
      const isOpen = navLinks.classList.toggle("open");
      navToggle.setAttribute("aria-expanded", isOpen ? "true" : "false");
    });
    navLinks.querySelectorAll("a").forEach((link) => {
      link.addEventListener("click", () => {
        navLinks.classList.remove("open");
        navToggle.setAttribute("aria-expanded", "false");
      });
    });
  }

  // Interactive Showcase Gallery (Views 1..5) + Lightbox
  const showcaseTabs = document.querySelectorAll(".showcase-tab");
  const showcaseSlides = document.querySelectorAll(".showcase-slide");
  const showcaseThumbs = document.querySelectorAll(".showcase-thumb");
  const showcaseTitle = document.getElementById("showcaseTitle");
  const showcaseCounter = document.getElementById("showcaseCounter");
  const showcasePrev = document.getElementById("showcasePrev");
  const showcaseNext = document.getElementById("showcaseNext");
  const lightbox = document.getElementById("lightbox");
  const lightboxImg = document.getElementById("lightboxImg");
  const lightboxCaption = document.getElementById("lightboxCaption");
  const lightboxClose = document.getElementById("lightboxClose");
  let activeSlide = 0;

  function setShowcaseSlide(idx) {
    if (!showcaseSlides.length) return;
    const total = showcaseSlides.length;
    activeSlide = ((idx % total) + total) % total;

    showcaseSlides.forEach((slide, i) => {
      slide.classList.toggle("active", i === activeSlide);
    });
    showcaseTabs.forEach((btn, i) => {
      const isActive = i === activeSlide;
      btn.classList.toggle("active", isActive);
      btn.setAttribute("aria-selected", isActive ? "true" : "false");
    });
    showcaseThumbs.forEach((thumb, i) => {
      thumb.classList.toggle("active", i === activeSlide);
    });

    const current = showcaseSlides[activeSlide];
    if (showcaseTitle && current?.dataset.title) {
      showcaseTitle.textContent = current.dataset.title;
    }
    if (showcaseCounter) {
      showcaseCounter.textContent = `${activeSlide + 1} / ${total}`;
    }
  }

  showcaseTabs.forEach((btn) => {
    btn.addEventListener("click", () => setShowcaseSlide(Number(btn.dataset.slide)));
  });
  showcaseThumbs.forEach((thumb) => {
    thumb.addEventListener("click", () => setShowcaseSlide(Number(thumb.dataset.slide)));
  });
  if (showcasePrev) {
    showcasePrev.addEventListener("click", () => setShowcaseSlide(activeSlide - 1));
  }
  if (showcaseNext) {
    showcaseNext.addEventListener("click", () => setShowcaseSlide(activeSlide + 1));
  }

  // Click screenshot to open fullscreen lightbox
  showcaseSlides.forEach((slide) => {
    const img = slide.querySelector("img");
    if (!img || !lightbox || !lightboxImg) return;
    img.addEventListener("click", () => {
      lightboxImg.src = img.src;
      lightboxImg.alt = img.alt;
      if (lightboxCaption) {
        lightboxCaption.textContent = slide.dataset.title || img.alt;
      }
      lightbox.hidden = false;
    });
  });

  function closeLightbox() {
    if (lightbox) lightbox.hidden = true;
    if (lightboxImg) lightboxImg.removeAttribute("src");
  }

  if (lightboxClose) {
    lightboxClose.addEventListener("click", closeLightbox);
  }
  if (lightbox) {
    lightbox.addEventListener("click", (e) => {
      if (e.target === lightbox) closeLightbox();
    });
  }

  document.addEventListener("keydown", (e) => {
    if (e.key === "Escape") {
      closeLightbox();
    } else if (e.key === "ArrowLeft" && document.activeElement?.tagName !== "INPUT") {
      setShowcaseSlide(activeSlide - 1);
    } else if (e.key === "ArrowRight" && document.activeElement?.tagName !== "INPUT") {
      setShowcaseSlide(activeSlide + 1);
    }
  });

  // Interactive install tabs
  const tabs = document.querySelectorAll(".tab");
  const panels = document.querySelectorAll(".code-panel");
  const copyBtn = document.getElementById("copyBtn");

  tabs.forEach((tab) => {
    tab.addEventListener("click", () => {
      tabs.forEach((t) => {
        t.classList.remove("active");
        t.setAttribute("aria-selected", "false");
      });
      panels.forEach((p) => p.classList.remove("active"));
      tab.classList.add("active");
      tab.setAttribute("aria-selected", "true");
      const target = document.getElementById(`panel-${tab.dataset.target}`);
      if (target) target.classList.add("active");
    });
  });

  if (copyBtn) {
    copyBtn.addEventListener("click", async () => {
      const active = document.querySelector(".code-panel.active code");
      if (!active) return;
      try {
        await navigator.clipboard.writeText(active.textContent.trim());
        copyBtn.textContent = "Copied!";
        setTimeout(() => (copyBtn.textContent = "Copy Command"), 1600);
      } catch {
        copyBtn.textContent = "Copy failed";
      }
    });
  }

  // Interactive Disk Usage Map Preview (supports mouse hover & mobile tap)
  const canvas = document.getElementById("sunburstCanvas");
  const readout = document.getElementById("sunburstReadout");
  if (!canvas || !canvas.getContext) return;
  const ctx = canvas.getContext("2d");

  const rings = [
    { label: "Home (42.4 GB)", start: 0.0, end: 0.42, r0: 44, r1: 88, color: "#0B1F3A" },
    { label: "System Apps (28.1 GB)", start: 0.42, end: 0.70, r0: 44, r1: 88, color: "#0EA5E9" },
    { label: "App Data (18.6 GB)", start: 0.70, end: 0.89, r0: 44, r1: 88, color: "#1D3B66" },
    { label: "Other (10.9 GB)", start: 0.89, end: 1.0, r0: 44, r1: 88, color: "#64748B" },
    { label: "Projects (24.0 GB)", start: 0.0, end: 0.24, r0: 92, r1: 132, color: "#1D3B66" },
    { label: "Cache (11.2 GB)", start: 0.24, end: 0.35, r0: 92, r1: 132, color: "#334155" },
    { label: "Media (7.2 GB)", start: 0.35, end: 0.42, r0: 92, r1: 132, color: "#475569" },
    { label: "Libraries (16.4 GB)", start: 0.42, end: 0.58, r0: 92, r1: 132, color: "#38BDF8" },
    { label: "Shared Data (11.7 GB)", start: 0.58, end: 0.70, r0: 92, r1: 132, color: "#7DD3FC" },
    { label: "Package Cache (11.8 GB)", start: 0.70, end: 0.82, r0: 92, r1: 132, color: "#0369A1" },
    { label: "Logs (6.8 GB)", start: 0.82, end: 0.89, r0: 92, r1: 132, color: "#38BDF8" },
    { label: "Extras (10.9 GB)", start: 0.89, end: 1.0, r0: 92, r1: 132, color: "#94A3B8" },
  ];

  const cx = canvas.width / 2;
  const cy = canvas.height / 2;
  let hovered = -1;

  function draw() {
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    rings.forEach((seg, idx) => {
      const a0 = -Math.PI / 2 + seg.start * Math.PI * 2 + 0.012;
      const a1 = -Math.PI / 2 + seg.end * Math.PI * 2 - 0.012;
      const expand = idx === hovered ? 4 : 0;

      ctx.beginPath();
      ctx.arc(cx, cy, seg.r1 + expand, a0, a1);
      ctx.arc(cx, cy, seg.r0, a1, a0, true);
      ctx.closePath();
      ctx.fillStyle = seg.color;
      ctx.globalAlpha = hovered === -1 || hovered === idx ? 1.0 : 0.72;
      ctx.fill();
    });

    ctx.globalAlpha = 1.0;
    ctx.fillStyle = "#0B1F3A";
    ctx.font = "700 15px -apple-system, BlinkMacSystemFont, sans-serif";
    ctx.textAlign = "center";
    ctx.fillText("100 GB", cx, cy - 2);
    ctx.fillStyle = "#64748B";
    ctx.font = "500 11px -apple-system, BlinkMacSystemFont, sans-serif";
    ctx.fillText("DRIVE", cx, cy + 14);
  }

  function hitTest(clientX, clientY) {
    const rect = canvas.getBoundingClientRect();
    const x = ((clientX - rect.left) / rect.width) * canvas.width - cx;
    const y = ((clientY - rect.top) / rect.height) * canvas.height - cy;
    const r = Math.hypot(x, y);
    let ang = Math.atan2(y, x) + Math.PI / 2;
    if (ang < 0) ang += Math.PI * 2;
    const frac = ang / (Math.PI * 2);

    const found = rings.findIndex(
      (s) => r >= s.r0 && r <= s.r1 && frac >= s.start && frac <= s.end
    );
    if (found !== hovered) {
      hovered = found;
      readout.textContent =
        found >= 0 ? rings[found].label : "Hover or tap any ring to see folder space";
      draw();
    }
  }

  canvas.addEventListener("mousemove", (e) => hitTest(e.clientX, e.clientY));
  canvas.addEventListener("click", (e) => hitTest(e.clientX, e.clientY));
  canvas.addEventListener("mouseleave", () => {
    hovered = -1;
    readout.textContent = "Hover or tap any ring to see folder space";
    draw();
  });

  draw();
})();

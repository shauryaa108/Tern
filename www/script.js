(() => {
  const year = document.getElementById('year');
  if (year) year.textContent = new Date().getFullYear();

  const links = [...document.querySelectorAll('.side-nav a')];
  const sections = links
    .map(link => document.querySelector(link.getAttribute('href')))
    .filter(Boolean);

  if ('IntersectionObserver' in window) {
    const observer = new IntersectionObserver(entries => {
      const visible = entries
        .filter(entry => entry.isIntersecting)
        .sort((a, b) => b.intersectionRatio - a.intersectionRatio)[0];
      if (!visible) return;
      links.forEach(link => {
        const active = link.getAttribute('href') === `#${visible.target.id}`;
        link.classList.toggle('active', active);
      });
    }, { rootMargin: '-20% 0px -60% 0px', threshold: [0, 0.15, 0.4] });
    sections.forEach(section => observer.observe(section));
  }
})();
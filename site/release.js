// Mostra a versão atual. Os botões funcionam mesmo se a consulta falhar.
fetch('https://api.github.com/repos/rafabios/ableton-xmixing/releases/latest').then(r => r.ok ? r.json() : null).then(r => {
  if (!r) return;
  const date = new Date(r.published_at).toLocaleDateString('pt-BR');
  for (const el of document.querySelectorAll('.version')) el.textContent = `Versão ${r.tag_name.replace(/^v/, '')}, de ${date}.`;
}).catch(() => {});

(() => {
  'use strict';

  const Q11_COMMANDS = [
    { op: 'FRONT', songID: 1, title: 'Kesariya', artist: 'Arijit Singh', duration: 268 },
    { op: 'FRONT', songID: 2, title: 'Tum Hi Ho', artist: 'Arijit Singh', duration: 262 },
    { op: 'REAR', songID: 3, title: 'Chaiyya Chaiyya', artist: 'Sukhwinder Singh', duration: 413 },
    { op: 'AFTER', targetSongID: 1, songID: 4, title: 'Apna Bana Le', artist: 'Arijit Singh', duration: 261 },
    { op: 'DEL_FRONT' },
    { op: 'DEL_ID', songID: 3 },
    { op: 'SEARCH', title: 'Apna Bana Le' },
  ];

  /* Exact fallback mirror matching src/queue.c pointer rules if C binary/server is unavailable. */
  const formatDuration = (sec) => {
    const safe = Math.max(0, Math.trunc(sec || 0));
    const m = String(Math.floor(safe / 60)).padStart(2, '0');
    const s = String(safe % 60).padStart(2, '0');
    return `${m}:${s}`;
  };

  const formatChain = (nodes) => {
    if (!nodes.length) return 'HEAD -> NULL';
    return `HEAD -> ${nodes.map((n) => `[S${n.songID}]`).join(' -> ')} -> NULL`;
  };

  const padRight = (text, width) => {
    const s = String(text);
    return s.length >= width ? s : s + ' '.repeat(width - s.length);
  };

  const buildStdoutText = (stepObj, showExplain) => {
    const lines = [`[Step ${stepObj.step}] ${stepObj.label} (${stepObj.status})`];
    if (showExplain && stepObj.explain) {
      lines.push(`[EXPLAIN] ${stepObj.explain}`);
    }
    lines.push(`  Chain : ${stepObj.chain}`);
    if (!stepObj.nodes.length) {
      lines.push('  Nodes : (empty queue - head == NULL)');
      lines.push('  Total : 0 songs | 0s (00:00)');
    } else {
      stepObj.nodes.forEach((n, idx) => {
        const durPad = String(n.duration).padStart(3, ' ');
        lines.push(
          `  [${idx + 1}] [S${n.songID}] ${padRight(n.title, 18)} | ${padRight(n.artist, 18)} | ${n.durationFmt} (${durPad}s) | addr=${n.addr} -> next=${n.nextAddr}`
        );
      });
      lines.push(
        `  Total : ${stepObj.count} song${stepObj.count === 1 ? '' : 's'} | ${stepObj.totalSeconds}s (${stepObj.totalFmt})`
      );
    }
    return lines.join('\n') + '\n';
  };

  function runMirrorTrace(commands, explainMode = true) {
    let nodes = [];
    let nextAddrVal = 0x1010;
    let allocations = 0;
    let frees = 0;
    const steps = [];

    const allocAddr = () => {
      const hex = '0x' + nextAddrVal.toString(16).padStart(8, '0');
      nextAddrVal += 0xe0;
      return hex;
    };

    const snapshot = (meta) => {
      const snapNodes = nodes.map((n, i) => ({
        songID: n.songID,
        title: n.title,
        artist: n.artist,
        duration: n.duration,
        durationFmt: formatDuration(n.duration),
        addr: n.addr,
        nextAddr: i + 1 < nodes.length ? nodes[i + 1].addr : 'NULL',
        nextSongID: i + 1 < nodes.length ? nodes[i + 1].songID : -1,
      }));
      const totalSeconds = snapNodes.reduce((sum, n) => sum + n.duration, 0);
      const stepObj = {
        step: steps.length,
        op: meta.op,
        label: meta.label,
        kind: meta.kind,
        explain: meta.explain,
        highlightSongID: meta.highlightSongID ?? -1,
        removedSongID: meta.removedSongID ?? -1,
        targetSongID: meta.targetSongID ?? -1,
        searchPosition: meta.searchPosition ?? -1,
        status: meta.status || 'OK',
        chain: formatChain(snapNodes),
        count: snapNodes.length,
        totalSeconds,
        totalFmt: formatDuration(totalSeconds),
        nodes: snapNodes,
      };
      stepObj.stdout = buildStdoutText(stepObj, explainMode);
      steps.push(stepObj);
    };

    snapshot({
      op: 'init',
      label: 'Initial empty queue',
      kind: 'init',
      explain: 'Queue starts empty with head = NULL (no heap nodes allocated).',
    });

    for (const cmd of commands) {
      const validate = () => {
        if (!Number.isInteger(cmd.songID) || cmd.songID <= 0 || !cmd.title?.trim() || !cmd.artist?.trim() || cmd.duration < 0) {
          return 'Invalid song input';
        }
        if (nodes.some((n) => n.songID === cmd.songID)) {
          return 'Duplicate songID';
        }
        return null;
      };

      if (cmd.op === 'FRONT') {
        const err = validate();
        if (err) {
          snapshot({
            op: 'insertAtFront',
            label: `Insert S${cmd.songID} at front (${err})`,
            kind: 'error',
            status: err,
            explain: err === 'Duplicate songID'
              ? `Rejected duplicate songID S${cmd.songID}; existing queue links left untouched.`
              : 'Aborted: require ID > 0, non-empty title/artist, duration >= 0.',
          });
          continue;
        }
        const prevHead = nodes[0]?.songID;
        nodes.unshift({ songID: cmd.songID, title: cmd.title.trim(), artist: cmd.artist.trim(), duration: Math.trunc(cmd.duration), addr: allocAddr() });
        allocations++;
        snapshot({
          op: 'insertAtFront',
          label: `Insert S${cmd.songID} at front - ${cmd.title.trim()}`,
          kind: 'insert',
          highlightSongID: cmd.songID,
          explain: prevHead == null
            ? `Queue was empty; set head = [S${cmd.songID}] and [S${cmd.songID}]->next = NULL.`
            : `Linked [S${cmd.songID}]->next to old head [S${prevHead}], then moved head to [S${cmd.songID}].`,
        });
      } else if (cmd.op === 'REAR') {
        const err = validate();
        if (err) {
          snapshot({
            op: 'insertAtRear',
            label: `Insert S${cmd.songID} at rear (${err})`,
            kind: 'error',
            status: err,
            explain: err === 'Duplicate songID'
              ? `Rejected duplicate songID S${cmd.songID}; existing queue links left untouched.`
              : 'Aborted: require ID > 0, non-empty title/artist, duration >= 0.',
          });
          continue;
        }
        const prevTail = nodes[nodes.length - 1]?.songID;
        nodes.push({ songID: cmd.songID, title: cmd.title.trim(), artist: cmd.artist.trim(), duration: Math.trunc(cmd.duration), addr: allocAddr() });
        allocations++;
        snapshot({
          op: 'insertAtRear',
          label: `Insert S${cmd.songID} at rear - ${cmd.title.trim()}`,
          kind: 'insert',
          highlightSongID: cmd.songID,
          explain: prevTail == null
            ? `Queue was empty; set head = [S${cmd.songID}] and [S${cmd.songID}]->next = NULL.`
            : `Walked temp to tail [S${prevTail}], then linked [S${prevTail}]->next = [S${cmd.songID}] -> NULL.`,
        });
      } else if (cmd.op === 'AFTER') {
        if (!nodes.length) {
          snapshot({
            op: 'insertAfter',
            label: `Insert S${cmd.songID} after S${cmd.targetSongID} (Queue is empty)`,
            kind: 'error',
            status: 'Queue is empty',
            targetSongID: cmd.targetSongID,
            explain: `Queue is empty; cannot locate target [S${cmd.targetSongID}] for insertAfter.`,
          });
          continue;
        }
        const err = validate();
        if (err) {
          snapshot({
            op: 'insertAfter',
            label: `Insert S${cmd.songID} after S${cmd.targetSongID} (${err})`,
            kind: 'error',
            status: err,
            targetSongID: cmd.targetSongID,
            explain: err === 'Duplicate songID'
              ? `Rejected duplicate songID S${cmd.songID}; existing queue links left untouched.`
              : 'Aborted: invalid song input.',
          });
          continue;
        }
        const idx = nodes.findIndex((n) => n.songID === cmd.targetSongID);
        if (idx === -1) {
          snapshot({
            op: 'insertAfter',
            label: `Insert S${cmd.songID} after S${cmd.targetSongID} (Song not found)`,
            kind: 'error',
            status: 'Song not found',
            targetSongID: cmd.targetSongID,
            explain: `Target [S${cmd.targetSongID}] not found; no memory allocated and no links changed.`,
          });
          continue;
        }
        const afterId = nodes[idx + 1]?.songID ?? -1;
        nodes.splice(idx + 1, 0, { songID: cmd.songID, title: cmd.title.trim(), artist: cmd.artist.trim(), duration: Math.trunc(cmd.duration), addr: allocAddr() });
        allocations++;
        snapshot({
          op: 'insertAfter',
          label: `Insert S${cmd.songID} after S${cmd.targetSongID} - ${cmd.title.trim()}`,
          kind: 'insert',
          highlightSongID: cmd.songID,
          targetSongID: cmd.targetSongID,
          explain: afterId === -1
            ? `Target [S${cmd.targetSongID}] was tail; set [S${cmd.targetSongID}]->next = [S${cmd.songID}] and [S${cmd.songID}]->next = NULL.`
            : `Spliced [S${cmd.songID}] between [S${cmd.targetSongID}] and [S${afterId}] (new->next = [S${afterId}], then [S${cmd.targetSongID}]->next = [S${cmd.songID}]).`,
        });
      } else if (cmd.op === 'DEL_FRONT') {
        if (!nodes.length) {
          snapshot({
            op: 'deleteFromFront',
            label: 'Delete from front (Queue is empty)',
            kind: 'error',
            status: 'Queue is empty',
            explain: 'Queue is empty (head == NULL); nothing to delete from front.',
          });
          continue;
        }
        const rem = nodes.shift();
        frees++;
        snapshot({
          op: 'deleteFromFront',
          label: `Delete from front (played S${rem.songID})`,
          kind: 'delete',
          removedSongID: rem.songID,
          explain: !nodes.length
            ? `Removed only node [S${rem.songID}], set head = NULL, and freed temp.`
            : `Advanced head from [S${rem.songID}] to [S${nodes[0].songID}], then freed old head [S${rem.songID}].`,
        });
      } else if (cmd.op === 'DEL_REAR') {
        if (!nodes.length) {
          snapshot({
            op: 'deleteFromRear',
            label: 'Delete from rear (Queue is empty)',
            kind: 'error',
            status: 'Queue is empty',
            explain: 'Queue is empty (head == NULL); nothing to delete from rear.',
          });
          continue;
        }
        if (nodes.length === 1) {
          const rem = nodes.pop();
          frees++;
          snapshot({
            op: 'deleteFromRear',
            label: `Delete from rear (removed S${rem.songID})`,
            kind: 'delete',
            removedSongID: rem.songID,
            explain: `Single-node case: freed [S${rem.songID}] and reset head = NULL.`,
          });
          continue;
        }
        const rem = nodes.pop();
        frees++;
        const newTail = nodes[nodes.length - 1].songID;
        snapshot({
          op: 'deleteFromRear',
          label: `Delete from rear (removed S${rem.songID})`,
          kind: 'delete',
          removedSongID: rem.songID,
          explain: `Walked prev to [S${newTail}] and temp to tail [S${rem.songID}]; set [S${newTail}]->next = NULL, then freed [S${rem.songID}].`,
        });
      } else if (cmd.op === 'DEL_ID') {
        if (!nodes.length) {
          snapshot({
            op: 'deleteSong',
            label: `Delete S${cmd.songID} by ID`,
            kind: 'error',
            status: 'Queue is empty',
            targetSongID: cmd.songID,
            explain: `Queue is empty (head == NULL); cannot delete [S${cmd.songID}].`,
          });
          continue;
        }
        const idx = nodes.findIndex((n) => n.songID === cmd.songID);
        if (idx === -1) {
          snapshot({
            op: 'deleteSong',
            label: `Delete S${cmd.songID} by ID`,
            kind: 'error',
            status: 'Song not found',
            targetSongID: cmd.songID,
            explain: `Target [S${cmd.songID}] not found after scanning to NULL; no pointers changed.`,
          });
          continue;
        }
        const prevId = idx > 0 ? nodes[idx - 1].songID : -1;
        const nextId = idx + 1 < nodes.length ? nodes[idx + 1].songID : -1;
        const [rem] = nodes.splice(idx, 1);
        frees++;
        let explain;
        if (idx === 0) {
          explain = !nodes.length
            ? `Target [S${rem.songID}] was the only node; freed it and set head = NULL.`
            : `Target [S${rem.songID}] was head; moved head to [S${nodes[0].songID}] and freed [S${rem.songID}].`;
        } else if (nextId === -1) {
          explain = `Target [S${rem.songID}] was tail; set prev [S${prevId}]->next = NULL, then freed [S${rem.songID}].`;
        } else {
          explain = `Bypassed middle node [S${rem.songID}]: set prev [S${prevId}]->next = [S${nextId}], then freed [S${rem.songID}].`;
        }
        snapshot({
          op: 'deleteSong',
          label: `Delete S${rem.songID} (${idx === 0 ? 'head' : nextId === -1 ? 'tail' : 'middle'} node)`,
          kind: 'delete',
          removedSongID: rem.songID,
          targetSongID: rem.songID,
          explain,
        });
      } else if (cmd.op === 'SEARCH') {
        const q = (cmd.title || '').trim().toLowerCase();
        const idx = nodes.findIndex((n) => n.title.toLowerCase() === q);
        const pos = idx >= 0 ? idx + 1 : -1;
        const foundId = idx >= 0 ? nodes[idx].songID : -1;
        snapshot({
          op: 'searchSongByTitle',
          label: `Search "${cmd.title.trim()}"`,
          kind: 'search',
          status: pos > 0 ? 'FOUND' : 'NOT FOUND',
          highlightSongID: foundId,
          searchPosition: pos,
          explain: pos > 0
            ? `Scanned ${pos} node(s) from head; matched "${nodes[idx].title}" at position ${pos} ([S${foundId}]).`
            : `Scanned all ${nodes.length} node(s) to NULL; "${cmd.title.trim()}" is not in queue.`,
        });
      }
    }

    const totalRemaining = nodes.length;
    return {
      project: 'SANGEET',
      problem: 'DSA Project Q11 - Music Play Queue (Singly Linked List)',
      source: 'interactive-mirror',
      explainMode,
      memory: {
        allocations,
        frees: frees + totalRemaining,
        liveNodes: 0,
      },
      steps,
    };
  }

  const STORAGE_KEY = 'sangeet_saved_queue_v1';

  /* State */
  const state = {
    trace: null,
    commands: [...Q11_COMMANDS],
    activeStep: 0,
    explain: true,
    stdoutScope: 'step', // 'step' | 'full'
    searchFilter: '',
    timer: null,
    liveBridge: false,
    isDirty: false,
    lastSaved: null,
  };

  /* DOM Refs */
  const el = {
    loadJsonBtn: document.getElementById('loadJsonBtn'),
    jsonFileInput: document.getElementById('jsonFileInput'),
    kpiNowTitle: document.getElementById('kpiNowTitle'),
    kpiNowMeta: document.getElementById('kpiNowMeta'),
    kpiNextTitle: document.getElementById('kpiNextTitle'),
    kpiNextMeta: document.getElementById('kpiNextMeta'),
    kpiDuration: document.getElementById('kpiDuration'),
    kpiDurationSec: document.getElementById('kpiDurationSec'),
    kpiCount: document.getElementById('kpiCount'),
    chainSummary: document.getElementById('chainSummary'),
    prevStepBtn: document.getElementById('prevStepBtn'),
    playBtn: document.getElementById('playBtn'),
    nextStepBtn: document.getElementById('nextStepBtn'),
    stepCounter: document.getElementById('stepCounter'),
    queueViewport: document.getElementById('queueViewport'),
    stepScrubber: document.getElementById('stepScrubber'),
    savePromptBanner: document.getElementById('savePromptBanner'),
    saveQueueBtn: document.getElementById('saveQueueBtn'),
    discardQueueBtn: document.getElementById('discardQueueBtn'),
    inputId: document.getElementById('inputId'),
    inputTitle: document.getElementById('inputTitle'),
    inputArtist: document.getElementById('inputArtist'),
    inputAfterId: document.getElementById('inputAfterId'),
    inputDeleteId: document.getElementById('inputDeleteId'),
    insertFrontBtn: document.getElementById('insertFrontBtn'),
    insertRearBtn: document.getElementById('insertRearBtn'),
    insertAfterBtn: document.getElementById('insertAfterBtn'),
    deleteFrontBtn: document.getElementById('deleteFrontBtn'),
    deleteRearBtn: document.getElementById('deleteRearBtn'),
    deleteIdBtn: document.getElementById('deleteIdBtn'),
    searchInput: document.getElementById('searchInput'),
    searchBtn: document.getElementById('searchBtn'),
    clearSearchBtn: document.getElementById('clearSearchBtn'),
    opFeedback: document.getElementById('opFeedback'),
    stdoutControls: document.getElementById('stdoutControls'),
    stdoutScopeBtn: document.getElementById('stdoutScopeBtn'),
    copyStdoutBtn: document.getElementById('copyStdoutBtn'),
    stdoutPanel: document.getElementById('stdoutPanel'),
  };

  function showFeedback(text, kind = '') {
    if (!text) {
      el.opFeedback.hidden = true;
      el.opFeedback.textContent = '';
      return;
    }
    el.opFeedback.hidden = false;
    el.opFeedback.textContent = text;
    el.opFeedback.className = 'op-feedback' + (kind ? ` ${kind}` : '');
  }

  function stopPlayback() {
    if (state.timer) {
      clearInterval(state.timer);
      state.timer = null;
    }
    el.playBtn.textContent = 'Play';
  }

  function makeArrow(label = 'next') {
    const wrap = document.createElement('div');
    wrap.className = 'link-arrow';
    wrap.setAttribute('aria-hidden', 'true');
    const lbl = document.createElement('span');
    lbl.textContent = label;
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    svg.setAttribute('width', '28');
    svg.setAttribute('height', '14');
    svg.setAttribute('viewBox', '0 0 28 14');
    svg.innerHTML = '<path d="M1 7h24m0 0-5-5m5 5-5 5" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/>';
    wrap.append(lbl, svg);
    return wrap;
  }

  function render() {
    const trace = state.trace;
    if (!trace || !trace.steps?.length) return;

    state.activeStep = Math.max(0, Math.min(state.activeStep, trace.steps.length - 1));
    const step = trace.steps[state.activeStep];
    const nodes = step.nodes || [];

    /* Header & KPIs */
    if (nodes[0]) {
      el.kpiNowTitle.textContent = `[S${nodes[0].songID}] ${nodes[0].title}`;
      el.kpiNowMeta.textContent = `${nodes[0].artist} · ${nodes[0].durationFmt}`;
    } else {
      el.kpiNowTitle.textContent = 'Empty (NULL)';
      el.kpiNowMeta.textContent = 'No song queued';
    }

    if (nodes[1]) {
      el.kpiNextTitle.textContent = `[S${nodes[1].songID}] ${nodes[1].title}`;
      el.kpiNextMeta.textContent = `${nodes[1].artist} · ${nodes[1].durationFmt}`;
    } else {
      el.kpiNextTitle.textContent = 'NULL';
      el.kpiNextMeta.textContent = nodes.length === 1 ? 'Single-node queue' : '—';
    }

    el.kpiDuration.textContent = step.totalFmt;
    el.kpiDurationSec.textContent = `${step.totalSeconds} second${step.totalSeconds === 1 ? '' : 's'}`;
    el.kpiCount.textContent = `${step.count} song${step.count === 1 ? '' : 's'}`;

    /* Queue View */
    el.chainSummary.textContent = step.chain;
    el.stepCounter.textContent = `Step ${step.step} / ${trace.steps.length - 1}`;
    el.prevStepBtn.disabled = state.activeStep === 0;
    el.nextStepBtn.disabled = state.activeStep >= trace.steps.length - 1;

    el.queueViewport.replaceChildren();
    const headAnchor = document.createElement('div');
    headAnchor.className = 'head-anchor';
    const headBadge = document.createElement('span');
    headBadge.className = 'head-badge';
    headBadge.textContent = 'HEAD';
    const headSub = document.createElement('span');
    headSub.className = 'head-sub';
    headSub.textContent = nodes[0] ? nodes[0].addr.slice(-6) : 'NULL';
    headAnchor.append(headBadge, headSub);
    el.queueViewport.appendChild(headAnchor);
    el.queueViewport.appendChild(makeArrow('ptr'));

    const q = state.searchFilter.trim().toLowerCase();
    if (!nodes.length) {
      const nullEl = document.createElement('div');
      nullEl.className = 'null-node';
      nullEl.textContent = 'NULL';
      const hint = document.createElement('span');
      hint.className = 'empty-hint';
      hint.textContent = 'Queue is empty — insert a song or step forward.';
      el.queueViewport.append(nullEl, hint);
    } else {
      nodes.forEach((n, idx) => {
        const card = document.createElement('article');
        card.className = 'node-card';
        if (idx === 0) card.classList.add('is-head');
        if (step.kind === 'insert' && step.highlightSongID === n.songID) card.classList.add('is-inserted');
        if (step.kind === 'insert' && step.targetSongID === n.songID) card.classList.add('is-target');

        const stepMatchedSearch = step.kind === 'search' && step.highlightSongID === n.songID;
        const liveMatchedSearch = q.length > 0 && n.title.toLowerCase().includes(q);
        if (stepMatchedSearch || liveMatchedSearch) {
          card.classList.add('is-search-match');
        } else if (q.length > 0) {
          card.classList.add('is-search-dim');
        }

        const top = document.createElement('div');
        top.className = 'node-top';
        const badges = document.createElement('div');
        badges.className = 'node-badges';
        const idPill = document.createElement('span');
        idPill.className = 'node-id';
        idPill.textContent = `S${n.songID}`;
        const pos = document.createElement('span');
        pos.className = 'node-pos';
        pos.textContent = `#${idx + 1}${idx === 0 ? ' HEAD' : idx === nodes.length - 1 ? ' TAIL' : ''}`;
        badges.append(idPill, pos);

        const delBtn = document.createElement('button');
        delBtn.type = 'button';
        delBtn.className = 'node-del-btn';
        delBtn.title = `deleteSong(${n.songID})`;
        delBtn.textContent = '×';
        delBtn.addEventListener('click', () => executeCommand({ op: 'DEL_ID', songID: n.songID }));
        top.append(badges, delBtn);

        const title = document.createElement('div');
        title.className = 'node-title';
        title.textContent = n.title;

        const artistRow = document.createElement('div');
        artistRow.className = 'node-artist-row';
        const artist = document.createElement('span');
        artist.className = 'node-artist';
        artist.textContent = n.artist;
        const dur = document.createElement('span');
        dur.className = 'node-dur';
        dur.textContent = `${n.durationFmt} (${n.duration}s)`;
        artistRow.append(artist, dur);

        const ptrs = document.createElement('div');
        ptrs.className = 'node-ptrs';
        const addrSpan = document.createElement('span');
        addrSpan.textContent = n.addr.length > 8 ? `0x…${n.addr.slice(-4)}` : n.addr;
        const nextSpan = document.createElement('span');
        nextSpan.textContent = n.nextAddr === 'NULL' ? 'next:NULL' : `→${n.nextAddr.length > 8 ? `0x…${n.nextAddr.slice(-4)}` : n.nextAddr}`;
        ptrs.append(addrSpan, nextSpan);

        card.append(top, title, artistRow, ptrs);
        el.queueViewport.appendChild(card);
        el.queueViewport.appendChild(makeArrow(idx === nodes.length - 1 ? 'next' : 'next'));
      });

      const nullEl = document.createElement('div');
      nullEl.className = 'null-node';
      nullEl.textContent = 'NULL';
      el.queueViewport.appendChild(nullEl);
    }

    /* Step scrubber */
    el.stepScrubber.replaceChildren();
    trace.steps.forEach((s) => {
      const chip = document.createElement('button');
      chip.type = 'button';
      chip.role = 'tab';
      chip.className = `step-chip kind-${s.kind}` + (s.step === state.activeStep ? ' active' : '');
      chip.setAttribute('aria-selected', String(s.step === state.activeStep));
      let shortLbl;
      if (s.op === 'init') {
        shortLbl = '0: Init';
      } else if (s.op === 'insertAtFront') {
        shortLbl = s.highlightSongID > 0 ? `${s.step}: +Front S${s.highlightSongID}` : `${s.step}: +Front (Err)`;
      } else if (s.op === 'insertAtRear') {
        shortLbl = s.highlightSongID > 0 ? `${s.step}: +Rear S${s.highlightSongID}` : `${s.step}: +Rear (Err)`;
      } else if (s.op === 'insertAfter') {
        shortLbl = s.targetSongID > 0 ? `${s.step}: +After S${s.targetSongID}` : `${s.step}: +After`;
      } else if (s.op === 'deleteFromFront') {
        shortLbl = `${s.step}: -Front`;
      } else if (s.op === 'deleteFromRear') {
        shortLbl = `${s.step}: -Rear`;
      } else if (s.op === 'deleteSong') {
        const id = s.targetSongID > 0 ? s.targetSongID : s.removedSongID;
        shortLbl = id > 0 ? `${s.step}: -S${id}` : `${s.step}: -ID`;
      } else if (s.op === 'searchSongByTitle') {
        shortLbl = `${s.step}: Search`;
      } else {
        shortLbl = `${s.step}: ${s.op}`;
      }
      chip.textContent = shortLbl;
      chip.addEventListener('click', () => {
        stopPlayback();
        state.activeStep = s.step;
        render();
      });
      el.stepScrubber.appendChild(chip);
    });

    /* Save changes prompt */
    el.savePromptBanner.hidden = !state.isDirty;

    /* Raw C stdout */
    if (state.stdoutScope === 'full') {
      el.stdoutPanel.textContent = trace.fullStdout
        || trace.steps.map((s) => s.stdout || buildStdoutText(s, state.explain)).join('\n');
      el.stdoutScopeBtn.textContent = 'Active Step';
    } else {
      el.stdoutPanel.textContent = step.stdout || buildStdoutText(step, state.explain);
      el.stdoutScopeBtn.textContent = 'Full Run';
    }
  }

  function snapshotForSave() {
    return JSON.parse(JSON.stringify({
      version: 1,
      commands: state.commands,
      activeStep: state.activeStep,
      trace: state.trace,
    }));
  }

  function loadSavedQueue() {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      if (!raw) return null;
      const parsed = JSON.parse(raw);
      if (!parsed || !Array.isArray(parsed.trace?.steps) || !parsed.trace.steps.length) {
        return null;
      }
      return {
        version: 1,
        commands: Array.isArray(parsed.commands) ? parsed.commands : [],
        activeStep: Number.isInteger(parsed.activeStep) ? parsed.activeStep : parsed.trace.steps.length - 1,
        trace: parsed.trace,
      };
    } catch {
      return null;
    }
  }

  function persistQueue() {
    const snap = snapshotForSave();
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(snap));
    } catch {
      showFeedback('Could not save to browser storage (storage may be full or disabled).', 'error');
      return false;
    }
    state.lastSaved = snap;
    state.isDirty = false;
    render();
    showFeedback('Changes saved — your queue will persist after refresh.', 'ok');
    return true;
  }

  async function executeCommand(cmd) {
    stopPlayback();
    /* Branch from the currently viewed step so operations apply to what is on screen. */
    const baseCommands = state.commands.slice(0, state.activeStep);
    const last = await runCommands([...baseCommands, cmd]);
    if (cmd.op !== 'SEARCH' && last && last.kind !== 'error') {
      state.isDirty = true;
      render();
    }
  }

  async function runCommands(commands) {
    state.commands = commands;
    if (state.liveBridge) {
      try {
        const res = await fetch('/api/run', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ commands, explain: state.explain }),
        });
        const data = await res.json();
        if (res.ok) {
          state.trace = data;
          state.activeStep = data.steps.length - 1;
          const last = data.steps[state.activeStep];
          showFeedback(last.explain, last.kind === 'error' ? 'error' : 'ok');
          render();
          return last;
        }
        if (data.blockedByOS) {
          state.liveBridge = false;
        }
      } catch {
        state.liveBridge = false;
      }
    }

    const mirrorTrace = runMirrorTrace(commands, state.explain);
    state.trace = mirrorTrace;
    state.activeStep = mirrorTrace.steps.length - 1;
    const last = mirrorTrace.steps[state.activeStep];
    showFeedback(last.explain, last.kind === 'error' ? 'error' : 'ok');
    render();
    return last;
  }

  function readSongForm() {
    return {
      songID: Number(el.inputId.value),
      title: el.inputTitle.value.trim(),
      artist: el.inputArtist.value.trim(),
      duration: 0,
    };
  }

  function bumpSuggestedId() {
    const step = state.trace?.steps?.[state.activeStep];
    const maxId = (step?.nodes || []).reduce((m, n) => Math.max(m, n.songID), 0);
    if (maxId >= Number(el.inputId.value)) {
      el.inputId.value = String(maxId + 1);
    }
  }

  /* Bindings */
  el.prevStepBtn.addEventListener('click', () => {
    stopPlayback();
    state.activeStep = Math.max(0, state.activeStep - 1);
    render();
  });

  el.nextStepBtn.addEventListener('click', () => {
    stopPlayback();
    state.activeStep = Math.min((state.trace?.steps?.length || 1) - 1, state.activeStep + 1);
    render();
  });

  el.playBtn.addEventListener('click', () => {
    if (state.timer) {
      stopPlayback();
      return;
    }
    if (state.activeStep >= (state.trace?.steps?.length || 1) - 1) {
      state.activeStep = 0;
    }
    el.playBtn.textContent = 'Pause';
    render();
    state.timer = setInterval(() => {
      if (state.activeStep >= state.trace.steps.length - 1) {
        stopPlayback();
        return;
      }
      state.activeStep++;
      render();
    }, 1150);
  });

  el.saveQueueBtn.addEventListener('click', () => {
    persistQueue();
  });

  el.discardQueueBtn.addEventListener('click', () => {
    if (!state.lastSaved) return;
    stopPlayback();
    const restored = JSON.parse(JSON.stringify(state.lastSaved));
    state.commands = restored.commands;
    state.trace = restored.trace;
    state.activeStep = restored.activeStep;
    state.isDirty = false;
    showFeedback('Discarded unsaved changes.', 'ok');
    render();
  });

  window.addEventListener('beforeunload', (ev) => {
    if (!state.isDirty) return;
    ev.preventDefault();
    ev.returnValue = '';
  });

  el.loadJsonBtn.addEventListener('click', () => el.jsonFileInput.click());
  el.jsonFileInput.addEventListener('change', (ev) => {
    const file = ev.target.files?.[0];
    if (!file) return;
    const reader = new FileReader();
    reader.onload = () => {
      try {
        const parsed = JSON.parse(String(reader.result));
        if (!Array.isArray(parsed.steps)) throw new Error('Invalid trace.json: missing steps[]');
        stopPlayback();
        state.trace = parsed;
        state.activeStep = Math.min(4, parsed.steps.length - 1);
        state.isDirty = true;
        showFeedback(`Loaded ${parsed.steps.length} steps from ${file.name}. Save changes to keep after refresh.`, 'ok');
        render();
      } catch (err) {
        showFeedback(err.message, 'error');
      }
    };
    reader.readAsText(file);
  });

  el.insertFrontBtn.addEventListener('click', async () => {
    await executeCommand({ op: 'FRONT', ...readSongForm() });
    bumpSuggestedId();
  });

  el.insertRearBtn.addEventListener('click', async () => {
    await executeCommand({ op: 'REAR', ...readSongForm() });
    bumpSuggestedId();
  });

  el.insertAfterBtn.addEventListener('click', async () => {
    await executeCommand({ op: 'AFTER', targetSongID: Number(el.inputAfterId.value), ...readSongForm() });
    bumpSuggestedId();
  });

  el.deleteFrontBtn.addEventListener('click', () => executeCommand({ op: 'DEL_FRONT' }));
  el.deleteRearBtn.addEventListener('click', () => executeCommand({ op: 'DEL_REAR' }));
  el.deleteIdBtn.addEventListener('click', () => executeCommand({ op: 'DEL_ID', songID: Number(el.inputDeleteId.value) }));

  el.searchInput.addEventListener('input', () => {
    state.searchFilter = el.searchInput.value;
    render();
  });

  el.searchBtn.addEventListener('click', () => {
    const title = el.searchInput.value.trim();
    if (!title) {
      showFeedback('Enter a song title to search.', 'error');
      return;
    }
    state.searchFilter = title;
    executeCommand({ op: 'SEARCH', title });
  });

  el.clearSearchBtn.addEventListener('click', () => {
    state.searchFilter = '';
    el.searchInput.value = '';
    render();
  });

  el.stdoutScopeBtn.addEventListener('click', () => {
    state.stdoutScope = state.stdoutScope === 'step' ? 'full' : 'step';
    render();
  });

  el.copyStdoutBtn.addEventListener('click', async () => {
    try {
      await navigator.clipboard.writeText(el.stdoutPanel.textContent || '');
      showFeedback('Copied raw C stdout log to clipboard.', 'ok');
    } catch {
      showFeedback('Clipboard copy blocked by browser permissions.', 'error');
    }
  });

  /* Initial Load: prefer saved queue in localStorage, then /dist/trace.json, then mirror. */
  async function init() {
    try {
      const healthRes = await fetch('/api/health');
      if (healthRes.ok) {
        const health = await healthRes.json();
        state.liveBridge = Boolean(health.cBinary);
      }
    } catch {
      state.liveBridge = false;
    }

    const saved = loadSavedQueue();
    if (saved) {
      state.commands = saved.commands;
      state.trace = saved.trace;
      state.activeStep = saved.activeStep;
      state.lastSaved = snapshotForSave();
      state.isDirty = false;
      render();
      return;
    }

    const candidateUrls = ['/dist/trace.json', '../dist/trace.json'];
    for (const url of candidateUrls) {
      try {
        const res = await fetch(url);
        if (!res.ok) continue;
        const json = await res.json();
        if (Array.isArray(json.steps) && json.steps.length) {
          state.trace = json;
          state.activeStep = Math.min(4, json.steps.length - 1);
          state.lastSaved = snapshotForSave();
          state.isDirty = false;
          render();
          return;
        }
      } catch {
        /* Try next URL or fall back */
      }
    }

    state.trace = runMirrorTrace(Q11_COMMANDS, state.explain);
    state.activeStep = Math.min(4, state.trace.steps.length - 1);
    state.lastSaved = snapshotForSave();
    state.isDirty = false;
    render();
  }

  init();
})();

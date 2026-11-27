'use strict';

// Offline preview only. This script deliberately performs no network requests
// and sends no commands. Control endpoints arrive in a later milestone.
document.addEventListener('DOMContentLoaded', () => {
  const status = document.getElementById('status');
  if (status) {
    status.textContent = 'Offline preview · not connected to a rover';
  }

  document.querySelectorAll('button').forEach((button) => {
    button.title = 'Disabled: firmware API and authentication are not implemented';
  });
});

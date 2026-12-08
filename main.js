
const revealElements = document.querySelectorAll(".reveal");
const navigationLinks = document.querySelectorAll(".navigation a");
const sections = [...document.querySelectorAll("main section[id]")];
const header = document.querySelector(".header");

const revealObserver = new IntersectionObserver((entries, observer) => {
    entries.forEach(entry => {
        if (!entry.isIntersecting) return;

        entry.target.classList.add("visible");
        observer.unobserve(entry.target);
    });
}, {
    threshold: 0.08,
    rootMargin: "0px 0px -35px 0px"
});

revealElements.forEach(element => revealObserver.observe(element));

let navigationFrame = false;
let currentHash = "";

const updateNavigation = () => {
    navigationFrame = false;

    if (!sections.length) return;

    const scrollPosition = window.scrollY;
    const viewportBottom = scrollPosition + window.innerHeight;
    const documentHeight = document.documentElement.scrollHeight;

    let activeSection = sections[0];

    if (viewportBottom >= documentHeight - 2) {
        activeSection = sections[sections.length - 1];
    } else {
        const activationPoint = (header?.offsetHeight || 0) + Math.min(120, window.innerHeight * 0.16);

        for (const section of sections) {
            if (section.getBoundingClientRect().top <= activationPoint) {
                activeSection = section;
            } else {
                break;
            }
        }
    }

    const activeHash = `#${activeSection.id}`;

    navigationLinks.forEach(link => {
        link.classList.toggle("active", link.getAttribute("href") === activeHash);
    });

    if (currentHash !== activeHash) {
        currentHash = activeHash;
        history.replaceState(null, "", activeHash);
    }
};

const requestNavigationUpdate = () => {
    if (navigationFrame) return;

    navigationFrame = true;
    requestAnimationFrame(updateNavigation);
};

window.addEventListener("scroll", requestNavigationUpdate, { passive: true });
window.addEventListener("resize", requestNavigationUpdate);

document.querySelectorAll('a[href^="#"]').forEach(link => {
    link.addEventListener("click", event => {
        const targetId = link.getAttribute("href").slice(1);
        const target = document.getElementById(targetId);

        if (!target) return;

        event.preventDefault();

        currentHash = `#${targetId}`;
        history.replaceState(null, "", currentHash);

        navigationLinks.forEach(navLink => {
            navLink.classList.toggle("active", navLink.getAttribute("href") === currentHash);
        });

        target.scrollIntoView({
            behavior: "smooth",
            block: "start"
        });

        requestNavigationUpdate();
    });
});

window.addEventListener("load", requestNavigationUpdate);

requestNavigationUpdate();
